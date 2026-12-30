#include "runtime_checks.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
#include <atomic>
#include <vector>

using namespace jet2::xbox360::runtime_probe;
int main() {
    for (unsigned i = 0; i < 10; ++i) {
        const auto* error = run();
        if (error) std::fprintf(stderr,"FAIL: %s\n",error);
        assert(!error);
    }
    // Verifica che il lock ricorsivo non diventi disponibile alla prima Give.
    sys::RecursiveLock recursive;
    std::atomic<bool> waiting{false}, acquired{false};
    recursive.Take(); recursive.Take();
    std::thread blocked([&]{
        waiting.store(true);
        recursive.Take();
        acquired.store(true);
        recursive.Give();
    });
    while (!waiting.load()) sys::Rest(0);
    recursive.Give();
    sys::Rest(5 * ms);
    assert(!acquired.load());
    recursive.Give();
    blocked.join();
    assert(acquired.load());

    // Più waiter concorrenti, tutti sbloccati da WakeAll con predicato protetto.
    sys::Lock lock;
    sys::Condition condition;
    unsigned ready = 0, finished = 0;
    bool release = false;
    std::vector<std::thread> waiters;
    for (unsigned i = 0; i < 6; ++i) waiters.emplace_back([&]{
        lock.Take();
        ++ready;
        condition.WakeAll();
        while (!release) (void)condition.Wait(lock);
        ++finished;
        lock.Give();
    });
    lock.Take();
    while (ready != 6) (void)condition.Wait(lock);
    release = true;
    condition.WakeAll();
    lock.Give();
    for (auto& t : waiters) t.join();
    assert(finished == 6);

    // Nessuna sovrascrittura dei pthread_t dei thread creati in parallelo.
    std::vector<std::thread> creators;
    for (unsigned i=0; i<4; ++i) creators.emplace_back([] {
        for (unsigned j=0; j<8; ++j) assert(!run());
    });
    for (auto& t : creators) t.join();
    std::puts("SYS_RUNTIME_HOST PASS: monotonic wait, recursive locks, wakeall, suspended start, concurrent join");
}
