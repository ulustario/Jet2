// Sottostrato time/locks e lifecycle pthread per Xbox 360.
// Stesse API di host/posix/sys.h: il target seleziona questo file, non sys_posix.cpp.
// Niente segnali POSIX o stack caller forniti: xsdk non implementa quelle API.
#include "../posix/sys.h"
#include <cerrno>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <new>
#include <sched.h>

namespace sys {
namespace {
constexpr uint64_t ns_per_second = 1000000000;
// Contatori solo diagnostici per-thread (nessun lock aggiuntivo nel percorso di wait).
thread_local uint64_t early_timeouts = 0;
thread_local uint64_t max_early_ns = 0;
void check(int result) noexcept {
    // Un errore di programmazione del lock non equivale a un timeout o a una wait riuscita.
    if (result != 0) std::abort();
}
bool as_timespec(uint64_t ns, timespec& value) noexcept {
    const auto seconds = ns / ns_per_second;
    if (seconds > static_cast<uint64_t>((std::numeric_limits<time_t>::max)())) return false;
    value.tv_sec = static_cast<time_t>(seconds);
    value.tv_nsec = static_cast<long>(ns % ns_per_second);
    return true;
}
struct Guard {
    Lock& lock;
    explicit Guard(Lock& l) : lock(l) { lock.Take(); }
    ~Guard() { lock.Give(); }
};
struct ThreadGate {
    Lock lock;
    Condition changed;
};
ThreadGate& gate() {
    // Inizializzazione thread-safe al primo uso, senza dipendenze dai servizi del gioco.
    static ThreadGate value;
    return value;
}
struct StartData {
    void* (*entry)(void*);
    void* argument;
};
void* enter_thread(void* opaque) {
    // Il creator detiene gate.lock durante pthread_create; qui si attende che
    // il suo pthread_t sia pubblicato prima di chiamare ThreadMain/ThisThread.
    StartData start{};
    {
        Guard guard(gate().lock);
        auto* data = static_cast<StartData*>(opaque);
        start = *data;
        data->~StartData();
        std::free(data);
    }
    return start.entry(start.argument);
}
}

RecursiveLock::RecursiveLock() {
    pthread_mutexattr_t attributes;
    check(pthread_mutexattr_init(&attributes));
    check(pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE));
    check(pthread_mutex_init(&mutex, &attributes));
    check(pthread_mutexattr_destroy(&attributes));
}
RecursiveLock::~RecursiveLock() { check(pthread_mutex_destroy(&mutex)); }
void RecursiveLock::Take() { check(pthread_mutex_lock(&mutex)); }
void RecursiveLock::Give() { check(pthread_mutex_unlock(&mutex)); }

uint64_t Nanoseconds() {
    timespec now{};
    check(clock_gettime(CLOCK_MONOTONIC, &now));
    const auto seconds = static_cast<uint64_t>(now.tv_sec);
    if (now.tv_sec < 0 || now.tv_nsec < 0 || now.tv_nsec >= static_cast<long>(ns_per_second) ||
        seconds > (UINT64_MAX - static_cast<uint64_t>(now.tv_nsec)) / ns_per_second) std::abort();
    return seconds * ns_per_second + static_cast<uint64_t>(now.tv_nsec);
}

Condition::Condition() {
    pthread_condattr_t attributes;
    check(pthread_condattr_init(&attributes));
    // Importante: i deadline di kernel.cpp sono basati su Nanoseconds(), non CLOCK_REALTIME.
    check(pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC));
    check(pthread_cond_init(&condition, &attributes));
    check(pthread_condattr_destroy(&attributes));
}
Condition::~Condition() { check(pthread_cond_destroy(&condition)); }
void Condition::WakeOne() { check(pthread_cond_signal(&condition)); }
void Condition::WakeAll() { check(pthread_cond_broadcast(&condition)); }
bool Condition::Wait(Lock& lock, uint64_t until) {
    if (!until) {
        check(pthread_cond_wait(&condition, &lock.mutex));
        return true;
    }
    timespec deadline{};
    if (!as_timespec(until, deadline)) std::abort();
    for (;;) {
        const auto before = Nanoseconds();
        if (before >= until) return false;
        const int result = pthread_cond_timedwait(&condition, &lock.mutex, &deadline);
        if (result != ETIMEDOUT) {
            check(result);
            return true; // segnale o risveglio spurio: il chiamante ricontrolla il predicato
        }
        // xsdk calcola i timeout NT con tick da 100 ns troncati; Xenia usa anche
        // clock kernel e PPC time-base distinti. ETIMEDOUT anticipato NON è il
        // raggiungimento del deadline assoluto di Jet2. Con mutex riacquisito
        // ricontrolliamo il medesimo deadline e riproviamo, senza allungarlo.
        const auto now = Nanoseconds();
        if (now >= until) return false;
        ++early_timeouts;
        const auto early = until - now;
        if (early > max_early_ns) max_early_ns = early;
    }
}

void Rest(uint64_t nanoseconds) {
    if (!nanoseconds) { check(sched_yield()); return; }
    timespec span{};
    if (!as_timespec(nanoseconds, span)) std::abort();
    while (nanosleep(&span, &span) != 0) {
        if (errno != EINTR) std::abort();
    }
}

void ThisThread(Stoppable* self) {
    // Per thread creati da StartThread il valore è già scritto dal creator.
    // Per il thread principale o una libreria è ancora nullo e si usa pthread_self.
    if (self->thread == pthread_t{}) self->thread = pthread_self();
}
bool StartThread(Stoppable* thread, void* (*main)(void*), void* data, void* stack, size_t bytes) {
    if (!thread || !main || thread->thread != pthread_t{}) { errno = EINVAL; return false; }
    // xsdk pthread_attr_setstacksize è disponibile; pthread_attr_setstack no.
    if (stack) { errno = ENOTSUP; return false; }
    pthread_attr_t attributes;
    int result = pthread_attr_init(&attributes);
    if (result) { errno = result; return false; }
    if (bytes) result = pthread_attr_setstacksize(&attributes, bytes);
    if (!result) {
        auto* storage = std::malloc(sizeof(StartData));
        if (!storage) result = ENOMEM;
        else {
            auto* start = new (storage) StartData{main, data};
            {
                Guard guard(gate().lock);
                result = pthread_create(&thread->thread, &attributes, enter_thread, start);
            }
            if (result) { start->~StartData(); std::free(start); }
        }
    }
    check(pthread_attr_destroy(&attributes));
    if (result) { thread->thread = {}; errno = result; return false; }
    return true;
}
void EndThread() {
    pthread_exit(nullptr);
    std::abort(); // pthread_exit non ritorna, anche con una dichiarazione SDK senza noreturn.
}
void JoinThread(Stoppable* thread) {
    check(pthread_join(thread->thread, nullptr));
    thread->thread = {};
}

// Gate cooperativo per thread avviato con CREATE_SUSPENDED o che entra in Park da sé.
// ResumeThread decrementa suspended prima di Go; wait e wake condividono un lock per
// impedire la perdita del segnale tra il test dell'atomica e l'ingresso in wait.
void Park(Stoppable* self) {
    auto& g = gate();
    Guard guard(g.lock);
    self->parked.store(true);
    while (self->suspended.load() > 0) (void)g.changed.Wait(g.lock);
    self->parked.store(false);
}
void Go(Stoppable*) {
    auto& g = gate();
    Guard guard(g.lock);
    g.changed.WakeAll();
}
// Non definire Stop(Stoppable*): SuspendThread asincrono richiede un meccanismo
// target sicuro rispetto a KernelCritical. Non sostituirlo con una falsa riuscita.
bool TryPriority(Stoppable* thread, int priority, int& effective) {
    if (!thread || thread->thread == pthread_t{} || priority < -15 || priority > 15) return false;
    sched_param param{};
    param.sched_priority = priority;
    if (pthread_setschedparam(thread->thread, SCHED_OTHER, &param)) return false;
    int policy = 0;
    if (pthread_getschedparam(thread->thread, &policy, &param)) return false;
    effective = param.sched_priority;
    return true;
}
void Priority(Stoppable* thread, int priority) {
    int effective = 0;
    (void)TryPriority(thread, priority, effective);
}
// Nessun unwinding cross-thread dimostrato: come sul vecchio POSIX, 0 significa non disponibile.
int Frames(Stoppable*, void**, int) { return 0; }
// SoundThread rimane del sottosistema audio.
}
extern "C" void Jet2RuntimeTimeoutDiagnostics(uint64_t* retries, uint64_t* max_early) {
    if (retries) *retries = sys::early_timeouts;
    if (max_early) *max_early = sys::max_early_ns;
}
