#pragma once
#include "../../../host/posix/sys.h"
#include <cerrno>
#include <cstdint>

namespace jet2::xbox360::runtime_probe {
constexpr uint64_t ms = 1000000;
struct Trial {
    sys::Stoppable thread;
    sys::Lock lock;
    sys::Condition condition;
    sys::RecursiveLock recursive;
    bool started = false, proceed = false;
    unsigned completed = 0;
};
inline void* worker(void* opaque) {
    auto& t = *static_cast<Trial*>(opaque);
    sys::ThisThread(&t.thread);
    if (t.thread.suspended.load() > 0) sys::Park(&t.thread);
    t.recursive.Take(); t.recursive.Take(); t.recursive.Give(); t.recursive.Give();
    t.lock.Take();
    t.started = true;
    t.condition.WakeAll();
    while (!t.proceed) (void)t.condition.Wait(t.lock);
    t.completed = 7;
    t.condition.WakeOne();
    t.lock.Give();
    t.thread.done.store(true);
    return nullptr;
}
inline const char* run() {
    const auto t0 = sys::Nanoseconds();
    sys::Rest(0);
    sys::Rest(5 * ms);
    const auto t1 = sys::Nanoseconds();
    if (t1 < t0 || t1 - t0 < 5 * ms) return "clock or sleep";
    sys::Lock lock;
    sys::Condition condition;
    lock.Take();
    const auto deadline = sys::Nanoseconds() + 10 * ms;
    bool woke = false;
    do { woke = condition.Wait(lock, deadline); } while (woke && sys::Nanoseconds() < deadline);
    lock.Give();
    if (woke || sys::Nanoseconds() < deadline) return "monotonic timed wait";

    Trial t;
    t.thread.suspended.store(1);
    // Gli stack espliciti del port PC sono rifiutati, non ignorati.
    std::uint8_t unsupported_stack = 0;
    if (sys::StartThread(&t.thread, worker, &t, &unsupported_stack, 0) || errno != ENOTSUP)
        return "caller stack rejected";
    if (!sys::StartThread(&t.thread, worker, &t, nullptr, 1 << 20))
        return "pthread create";
    const auto parked_deadline = sys::Nanoseconds() + 2000 * ms;
    while (!t.thread.parked.load() && sys::Nanoseconds() < parked_deadline) sys::Rest(ms);
    t.lock.Take();
    const bool was_suspended = t.thread.parked.load() && !t.started;
    t.lock.Give();
    t.thread.suspended.store(0);
    sys::Go(&t.thread);
    t.lock.Take();
    const auto work_deadline = sys::Nanoseconds() + 2000 * ms;
    while (!t.started && t.condition.Wait(t.lock, work_deadline)) {}
    const bool started = t.started;
    t.proceed = true;
    t.condition.WakeAll();
    const auto finish_deadline = sys::Nanoseconds() + 2000 * ms;
    while (!t.completed && t.condition.Wait(t.lock, finish_deadline)) {}
    const auto completed = t.completed;
    t.lock.Give();
    sys::JoinThread(&t.thread);
    if (!was_suspended || !started || completed != 7 || !t.thread.done.load() || t.thread.parked.load())
        return "create suspended, wake, join";
    return nullptr;
}
}
