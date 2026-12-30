// Test dei call-site host/posix/kernel.cpp e host/threads.cpp reali selezionati con JET2_XBOX360_TARGET.
#include <windows.h>
#include <cassert>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>

extern "C" HANDLE __stdcall HostCreateThread(SECURITY_ATTRIBUTES*, SIZE_T, LPTHREAD_START_ROUTINE, void*, DWORD, DWORD*);
extern "C" void __stdcall HostSuspendThread(HANDLE thread);

// Solo allocazioni di servizio per il test: il port CRT non viene modificato.
extern "C" void* KernelHeapAlloc(HANDLE, DWORD, SIZE_T bytes) { return std::calloc(1, bytes ? bytes : 1); }
extern "C" BOOL KernelHeapFree(HANDLE, DWORD, void* p) { std::free(p); return TRUE; }
extern "C" void* HostLowAlloc(void*, SIZE_T, DWORD, DWORD) {
    // Il percorso target non deve più richiedere un buffer stack del gioco.
    assert(false && "target should use native pthread stack");
    return nullptr;
}
extern "C" BOOL KernelVirtualFree(void*, SIZE_T, DWORD) {
    assert(false && "target stack freed by pthread");
    return FALSE;
}
[[noreturn]] void HostFatal(const char* message, ...) {
    std::fprintf(stderr, "%s\n", message);
    std::abort();
}
struct State { std::atomic<unsigned> counter{0}; std::atomic<bool> stop{false}; };
static DWORD WINAPI routine(void* opaque) {
    auto& state = *static_cast<State*>(opaque);
    while (!state.stop.load()) {
        state.counter.fetch_add(1);
        SleepEx(1, TRUE);  // safe point APC del percorso reale CAlertableThread
    }
    return 17;
}
static DWORD WINAPI trivial(void*) { return 31; }
int main() {
    LARGE_INTEGER before{}, after{}, frequency{};
    assert(QueryPerformanceFrequency(&frequency) && frequency.QuadPart == 10000000);
    assert(QueryPerformanceCounter(&before)); Sleep(5);
    assert(QueryPerformanceCounter(&after) && after.QuadPart > before.QuadPart);
    CRITICAL_SECTION section{};
    InitializeCriticalSection(&section);
    EnterCriticalSection(&section); EnterCriticalSection(&section);
    LeaveCriticalSection(&section); LeaveCriticalSection(&section); DeleteCriticalSection(&section);
    State state;
    DWORD tid = 0;
    HANDLE h = HostCreateThread(nullptr, 0, routine, &state, CREATE_SUSPENDED, &tid);
    assert(h && tid && GetThreadId(h) == tid);
    Sleep(12);
    assert(state.counter.load() == 0);
    assert(SetThreadPriority(h, 0) && GetThreadPriority(h) == 0);
    assert(!SetThreadPriority(h, 1000));
    assert(ResumeThread(h) == 1);
    auto start = GetTickCount64();
    while (!state.counter.load() && GetTickCount64() - start < 2000) Sleep(1);
    assert(state.counter.load() > 0);

    // Non dichiarare successo per sospensione esterna arbitraria.
    assert(SuspendThread(h) == DWORD(-1) && GetLastError() == 50);
    HostSuspendThread(h);  // invia APC, il worker si sospende da sé
    const auto parked_count = state.counter.load();
    Sleep(12);
    assert(state.counter.load() == parked_count);
    assert(ResumeThread(h) == 1);
    start = GetTickCount64();
    while (state.counter.load() == parked_count && GetTickCount64() - start < 2000) Sleep(1);
    assert(state.counter.load() > parked_count);
    state.stop.store(true);
    assert(WaitForSingleObject(h, 2000) == WAIT_OBJECT_0);
    DWORD code = 0;
    assert(GetExitCodeThread(h, &code) && code == 17);
    assert(CloseHandle(h));
    // Un secondo avvio esercita anche la join e pulizia dei thread conclusi nel kernel.
    h = HostCreateThread(nullptr, 0, trivial, nullptr, 0, &tid);
    assert(h && WaitForSingleObject(h, 2000) == WAIT_OBJECT_0 && GetExitCodeThread(h, &code) && code == 31);
    assert(CloseHandle(h));
    std::puts("KERNEL_THREAD_HOST PASS: native stack, suspended create, explicit async rejection, APC park/resume, join");
}
