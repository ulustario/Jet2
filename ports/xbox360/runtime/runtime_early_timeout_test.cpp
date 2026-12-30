#include "runtime_checks.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
#include <atomic>
namespace {
thread_local unsigned injected=0;
thread_local bool inject=false;
}
extern "C" int __real_pthread_cond_timedwait(pthread_cond_t*,pthread_mutex_t*,const timespec*);
extern "C" int __wrap_pthread_cond_timedwait(pthread_cond_t* cond,pthread_mutex_t* mutex,const timespec* end) {
    if(inject && injected<4) {
        ++injected;
        // API contract: returns with caller mutex held. No artificial clock change.
        return ETIMEDOUT;
    }
    return __real_pthread_cond_timedwait(cond,mutex,end);
}
int main() {
    using namespace jet2::xbox360::runtime_probe;
    for(unsigned iteration=0;iteration<30;iteration++){
        injected=0;inject=true;
        const auto* error=run();
        assert(!error && injected==4);
        inject=false;
    }
    uint64_t retries=0, max_early=0;
    Jet2RuntimeTimeoutDiagnostics(&retries,&max_early);
    assert(retries>=120 && max_early>0);
    // Vero risveglio prima del deadline: il retry non trasforma i segnali in timeout.
    sys::Lock lock;
    sys::Condition cond;
    bool ready=false;
    lock.Take();
    std::thread worker([&]{
        lock.Take();
        ready=true;
        cond.WakeOne();
        lock.Give();
    });
    injected=0;inject=true;
    const auto deadline=sys::Nanoseconds()+1000*ms;
    bool woke=false;
    while(!ready&&(woke=cond.Wait(lock,deadline))) {}
    lock.Give();
    worker.join();
    assert(woke && ready && injected==4 && sys::Nanoseconds()<deadline);
    std::puts("PASS: 120 injected early timeouts, strict deadlines, real signal wakes");
}
