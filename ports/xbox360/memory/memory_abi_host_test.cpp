// Test host Linux x86_64 delle funzioni ABI reali, con emulazione minimale delle chiamate NT.
// I mapping sono reali sotto 4GB (MAP_32BIT è esclusivamente nel test, non nel port).
#include "../../../host/xbox360/memory_abi.hpp"
#include <xsdk/kernel.h>
#include <sys/mman.h>
#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <unordered_map>
#include <vector>

static std::unordered_map<void*, std::uint32_t> allocations;
static std::atomic<bool> fail_commit{false}, fail_decommit{false}, fail_release{false}, fail_protect{false};
static std::atomic<unsigned> callbacks{0};
static std::atomic<void*> nested{nullptr};
static int unix_protection(std::uint32_t protect) {
    if (protect == PAGE_READWRITE) return PROT_READ | PROT_WRITE;
    if (protect == PAGE_READONLY) return PROT_READ;
    return PROT_NONE;
}
static constexpr NTSTATUS error = static_cast<NTSTATUS>(0xC000000D);
extern "C" NTSTATUS NtAllocateVirtualMemory(void** base, std::uint32_t* bytes, std::uint32_t type, std::uint32_t protection, std::uint32_t) {
    if (type == MEM_RESERVE) {
        const auto raw = mmap(nullptr, *bytes + 0x10000, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
        if (raw == MAP_FAILED) return error;
        const auto original = reinterpret_cast<std::uintptr_t>(raw);
        const auto aligned = (original + 0xFFFF) & ~std::uintptr_t(0xFFFF);
        const auto prefix = aligned - original;
        const auto suffix = 0x10000 - prefix;
        if (prefix) assert(munmap(raw, prefix) == 0);
        if (suffix) assert(munmap(reinterpret_cast<void*>(aligned + *bytes), suffix) == 0);
        *base = reinterpret_cast<void*>(aligned);
        assert(allocations.emplace(*base, *bytes).second);
        return 0;
    }
    if (type == MEM_COMMIT && !fail_commit.exchange(false))
        return mprotect(*base, *bytes, unix_protection(protection)) == 0 ? 0 : error;
    return error;
}
extern "C" NTSTATUS NtFreeVirtualMemory(void** base, std::uint32_t* bytes, std::uint32_t type, std::uint32_t) {
    if (type == MEM_RELEASE && *bytes == 0 && !fail_release.exchange(false)) {
        auto it = allocations.find(*base);
        if (it == allocations.end() || munmap(*base, it->second)) return error;
        allocations.erase(it);
        return 0;
    }
    if (type == MEM_DECOMMIT && !fail_decommit.exchange(false)) {
        return mprotect(*base, *bytes, PROT_NONE) == 0 && madvise(*base, *bytes, MADV_DONTNEED) == 0 ? 0 : error;
    }
    return error;
}
extern "C" NTSTATUS NtProtectVirtualMemory(void** base, std::uint32_t* bytes, std::uint32_t protect, std::uint32_t* old, std::uint32_t) {
    *old = PAGE_READWRITE; // il tracker del port restituisce il valore logico precedente
    return !fail_protect.exchange(false) && mprotect(*base, *bytes, unix_protection(protect)) == 0 ? 0 : error;
}
// È la stessa firma del callback reale, il test verifica esplicitamente la rientranza.
void WideBlockFreed(void* base, std::size_t size) {
    ++callbacks;
    assert(HostOwns(base) && HostVirtualRunBytes(base) == size);
    assert(!KernelVirtualFree(base, 0, MEM_RELEASE));
    auto other = nested.exchange(nullptr);
    if (other) assert(KernelVirtualFree(other, 0, MEM_RELEASE));
}
int main() {
    assert(!HostLowAlloc(nullptr, 0, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    assert(!HostLowAlloc(nullptr, UINT32_MAX, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    assert(!HostLowAlloc(nullptr, 1, 0xDEAD, PAGE_READWRITE));
    assert(!HostLowAlloc(nullptr, 1, MEM_RESERVE, 0xDEAD));
    assert(!HostLowAlloc(reinterpret_cast<void*>(0x10000), 1, MEM_RESERVE, PAGE_READWRITE));
    auto* a = static_cast<std::uint8_t*>(HostLowAlloc(nullptr, 0x10001, MEM_RESERVE, PAGE_READWRITE));
    assert(a && !(reinterpret_cast<std::uintptr_t>(a) & 0xFFFF) && HostVirtualRunBytes(a) == 0x20000);
    assert(HostOwns(a + 0x1FFFF) && !HostVirtualReadable(a, 1));
    std::uint32_t old = 99;
    assert(!VirtualProtect(a, 1, PAGE_READONLY, &old) && old == 99);
    assert(KernelVirtualAlloc(a + 11, 5, MEM_COMMIT, PAGE_READWRITE) == a);
    assert(HostVirtualReadable(a, 0x1000) && !HostVirtualReadable(a, 0x1001));
    assert(a[0] == 0 && a[0xFFF] == 0);
    a[0] = 45; a[0xFFF] = 92;
    assert(KernelVirtualAlloc(a, 1, MEM_COMMIT, PAGE_READWRITE) == a && a[0] == 45);
    assert(!KernelVirtualAlloc(a, 0x2000, MEM_COMMIT, PAGE_READWRITE)); // misto: non committiamo in parte
    assert(!KernelVirtualAlloc(a, 1, MEM_COMMIT, PAGE_READONLY));
    assert(!KernelVirtualAlloc(a + 0x1FFFF, 2, MEM_COMMIT, PAGE_READWRITE)); // attraversa il run
    fail_protect = true;
    assert(!VirtualProtect(a, 1, PAGE_READONLY, &old) && old == 99);
    assert(VirtualProtect(a, 1, PAGE_READONLY, &old) && old == PAGE_READWRITE);
    assert(HostVirtualReadable(a, 1));
    assert(VirtualProtect(a, 1, PAGE_NOACCESS, &old) && old == PAGE_READONLY);
    assert(!HostVirtualReadable(a, 1));
    assert(VirtualProtect(a, 1, PAGE_READWRITE, &old) && old == PAGE_NOACCESS && a[0] == 45);
    fail_decommit = true;
    assert(!KernelVirtualFree(a, 1, MEM_DECOMMIT) && HostVirtualReadable(a, 1) && a[0] == 45);
    assert(KernelVirtualFree(a + 10, 1, MEM_DECOMMIT));
    assert(HostOwns(a) && !HostVirtualReadable(a, 1));
    assert(KernelVirtualAlloc(a, 1, MEM_COMMIT, PAGE_READWRITE) == a && a[0] == 0 && a[0xFFF] == 0);
    assert(!KernelVirtualFree(a + 0x10000, 0, MEM_RELEASE));
    assert(!KernelVirtualFree(a, 1, MEM_RELEASE));
    assert(!KernelVirtualFree(nullptr, 0, MEM_RELEASE));
    assert(HostVirtualRunBytes(a + 1) == 0);
    assert(!KernelVirtualFree(a + 0x1FFFF, 2, MEM_DECOMMIT));
    assert(KernelVirtualFree(a, 0, MEM_DECOMMIT) && HostOwns(a) && !HostVirtualReadable(a, 1));
    assert(KernelVirtualAlloc(a, 0x1000, MEM_COMMIT, PAGE_READWRITE) == a);
    auto* b = static_cast<std::uint8_t*>(KernelVirtualAlloc(nullptr, 1, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    assert(b && b != a && b[0] == 0); b[0] = 99;
    nested = b;
    fail_release = false;
    assert(KernelVirtualFree(a, 0, MEM_RELEASE)); // durante callback libera anche b, non si blocca
    assert(!HostOwns(a) && !HostOwns(b) && callbacks == 2);
    assert(!KernelVirtualFree(a, 0, MEM_RELEASE) && callbacks == 2);
    auto* c = static_cast<std::uint8_t*>(KernelVirtualAlloc(nullptr, 1, MEM_COMMIT, PAGE_READWRITE));
    assert(c && c[0] == 0); c[0] = 13;
    fail_release = true;
    assert(!KernelVirtualFree(c, 0, MEM_RELEASE) && HostOwns(c) && c[0] == 13);
    assert(KernelVirtualFree(c, 0, MEM_RELEASE) && !HostOwns(c));
    fail_commit = true;
    assert(!HostLowAlloc(nullptr, 0x10001, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) && allocations.empty());

    std::vector<std::thread> threads;
    for (unsigned i = 0; i < 4; ++i) threads.emplace_back([i] {
        for (unsigned j = 0; j < 32; ++j) {
            auto* p = static_cast<std::uint8_t*>(KernelVirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
            assert(p && HostOwns(p) && HostVirtualReadable(p, 0x1000));
            p[0] = std::uint8_t(i + j);
            assert(p[0] == i + j);
            assert(KernelVirtualFree(p, 0, MEM_RELEASE));
        }
    });
    for (auto& t : threads) t.join();
    assert(allocations.empty() && callbacks == 132);
    std::puts("VM_ABI_HOST PASS: reserve/commit/decommit/recommit/protect, callback, rollback, multithread");
}
