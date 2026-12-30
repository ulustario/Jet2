#include "../../../host/xbox360/page_runs.hpp"
#include <array>
#include <cassert>
#include <cstdio>

using namespace jet2::xbox360;
struct FakeProvider {
    std::uint32_t next = 0x10000, lastBase = 0, lastSize = 0;
    bool rejectFree = false;
    unsigned releases = 0;
    std::uint32_t allocate(std::uint32_t bytes) {
        lastSize = bytes;
        return next;
    }
    bool release(std::uint32_t base, std::uint32_t bytes) {
        ++releases;
        lastBase = base; lastSize = bytes;
        return !rejectFree;
    }
};
int main() {
    PageRuns32 runs;
    std::uint32_t rounded = 19;
    assert(!PageRuns32::round_size(0, rounded) && rounded == 19);
    assert(PageRuns32::round_size(1, rounded) && rounded == 0x10000);
    assert(PageRuns32::round_size(0x10001, rounded) && rounded == 0x20000);
    assert(PageRuns32::round_size(0xFFFF0000ULL, rounded) && rounded == 0xFFFF0000);
    assert(!PageRuns32::round_size(0xFFFF0001ULL, rounded));
    assert(!PageRuns32::round_size(UINT64_MAX, rounded));

    assert(!runs.claim(0, 0x10000));
    assert(!runs.claim(0x10001, 0x10000));
    assert(!runs.claim(0x10000, 0x10001));
    assert(!runs.claim(0xFFFF0000, 0x20000));

    assert(runs.claim(0x10000, 0x20000));
    assert(runs.claim(0x30000, 0x10000));
    assert(runs.owns(0x2FFFF) && runs.owns(0x30000) && !runs.owns(0x40000));
    assert(runs.run_bytes(0x10000) == 0x20000 && runs.run_bytes(0x30000) == 0x10000);
    assert(!runs.claim(0x20000, 0x30000) && !runs.owns(0x40000));
    assert(runs.run_bytes(0x20000) == 0 && !runs.forget(0x20000));
    assert(!runs.forget(0x10001));
    assert(runs.forget(0x10000) && !runs.owns(0x2FFFF) && runs.owns(0x30000));
    assert(!runs.forget(0x10000));
    assert(runs.claim(0x10000, 0x20000));

    assert(runs.claim(0xFFFF0000, 0x10000));
    assert(runs.owns(0xFFFFFFFF) && runs.run_bytes(0xFFFF0000) == 0x10000);
    assert(runs.forget(0xFFFF0000) && !runs.owns(0xFFFFFFFF));

    // Verifica confini delle bitmap e run numerosi, senza usare / riservare memoria reale.
    PageRuns32 full;
    assert(full.claim(0x10000, 0xFFFF0000));
    assert(full.run_bytes(0x10000) == 0xFFFF0000 && full.owns(0xFFFFFFFF));
    assert(!full.claim(0xFFFF0000, 0x10000));
    assert(full.forget(0x10000) && !full.owns(0xFFFFFFFF));

    FakeProvider provider;
    PageArena32<FakeProvider> arena(provider);
    assert(arena.take(65999) == 0x10000 && provider.lastSize == 0x20000);
    assert(arena.owns(0x2FFFF));
    provider.next = 0x30000;
    assert(arena.take(5) == 0x30000);
    provider.rejectFree = true;
    assert(!arena.give(0x10000) && arena.owns(0x10001));
    assert(provider.lastBase == 0x10000 && provider.lastSize == 0x20000);
    const auto releases = provider.releases;
    assert(!arena.give(0x20000) && provider.releases == releases);
    provider.rejectFree = false;
    assert(arena.give(0x10000) && !arena.owns(0x10000) && arena.owns(0x30000));
    assert(!arena.give(0x10000));
    provider.next = 0;
    assert(!arena.take(0x10000));
    assert(arena.give(0x30000));
    std::puts("PAGE_RUNS32 PASS: rounding, membership, adjacency, overlap, end, release rollback");
}
