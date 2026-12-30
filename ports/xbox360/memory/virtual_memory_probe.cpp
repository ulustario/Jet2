#include "../../../host/xbox360/memory_abi.hpp"
#include <xsdk/kernel.h>
#include "xsdk/log.h"
#include <cstdint>

#ifdef JET2_VIRTUAL_MEMORY_TEST_STUB
// Solo il probe sostituisce il callback del gioco. Il port completo usa WideFiles.cpp.
static unsigned released = 0;
static bool callback_ok = true;
static void* nested = nullptr;
void WideBlockFreed(void* base, std::size_t bytes) {
    ++released;
    // Rientra nel layer di memoria: il lock non deve essere trattenuto durante il callback.
    callback_ok = callback_ok && HostOwns(base) && HostVirtualRunBytes(base) == bytes &&
                  !KernelVirtualFree(base, 0, MEM_RELEASE);
    if (nested) {
        auto* p = nested;
        nested = nullptr;
        callback_ok = callback_ok && KernelVirtualFree(p, 0, MEM_RELEASE);
    }
}
#endif
static int fail(const char* reason) { xsdk_log_write(reason); return 1; }

int run_virtual_memory_probe() {
    static_assert(sizeof(void*) == 4, "Il programma deve essere PPC32");
    static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__, "Il programma deve essere big endian");
    auto* a = static_cast<std::uint8_t*>(HostLowAlloc(nullptr, 0x10001, MEM_RESERVE, PAGE_READWRITE));
    if (!a || (reinterpret_cast<std::uintptr_t>(a) & 0xFFFF) || HostVirtualRunBytes(a) != 0x20000 ||
        !HostOwns(a + 0x1FFFF) || HostVirtualReadable(a, 1)) return fail("XENON_VM FAIL: reserve");
    if (KernelVirtualAlloc(a + 17, 1, MEM_COMMIT, PAGE_READWRITE) != a || !HostVirtualReadable(a, 4096) ||
        HostVirtualReadable(a, 4097)) return fail("XENON_VM FAIL: commit page");
    auto* p = static_cast<volatile std::uint8_t*>(a);
    if (p[0] != 0 || p[4095] != 0) return fail("XENON_VM FAIL: zero first commit");
    p[0] = 0xA7; p[4095] = 0xD4;
    if (KernelVirtualAlloc(a, 1, MEM_COMMIT, PAGE_READWRITE) != a || p[0] != 0xA7 || p[4095] != 0xD4)
        return fail("XENON_VM FAIL: repeated commit");
    if (KernelVirtualAlloc(a, 8192, MEM_COMMIT, PAGE_READWRITE) || KernelVirtualAlloc(a + 0x1FFFF, 2, MEM_COMMIT, PAGE_READWRITE))
        return fail("XENON_VM FAIL: invalid range accepted");
    std::uint32_t old = 0;
    if (!VirtualProtect(a, 1, PAGE_READONLY, &old) || old != PAGE_READWRITE ||
        !VirtualProtect(a, 1, PAGE_NOACCESS, &old) || old != PAGE_READONLY ||
        HostVirtualReadable(a, 1) ||
        !VirtualProtect(a, 1, PAGE_READWRITE, &old) || old != PAGE_NOACCESS || p[0] != 0xA7)
        return fail("XENON_VM FAIL: protect");
    if (!KernelVirtualFree(a + 10, 1, MEM_DECOMMIT) || !HostOwns(a) || HostVirtualReadable(a, 1))
        return fail("XENON_VM FAIL: decommit");
    if (KernelVirtualAlloc(a, 1, MEM_COMMIT, PAGE_READWRITE) != a || p[0] != 0 || p[4095] != 0)
        return fail("XENON_VM FAIL: recommit zero");
    auto* b = static_cast<std::uint8_t*>(KernelVirtualAlloc(nullptr, 1, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!b || b == a || b[0] != 0) return fail("XENON_VM FAIL: second allocation");
    b[0] = 47;
    if (KernelVirtualFree(a + 0x10000, 0, MEM_RELEASE) || KernelVirtualFree(a, 1, MEM_RELEASE))
        return fail("XENON_VM FAIL: invalid release");
#ifdef JET2_VIRTUAL_MEMORY_TEST_STUB
    const auto previous = released;
    nested = b;
    if (!KernelVirtualFree(a, 0, MEM_RELEASE) || HostOwns(a) || HostOwns(b) || !callback_ok || released != previous + 2)
        return fail("XENON_VM FAIL: reentrant release");
#else
    if (!KernelVirtualFree(a, 0, MEM_RELEASE) || HostOwns(a) || !HostOwns(b) || b[0] != 47 ||
        !KernelVirtualFree(b, 0, MEM_RELEASE)) return fail("XENON_VM FAIL: release");
#endif
    if (KernelVirtualFree(a, 0, MEM_RELEASE) || KernelVirtualFree(b, 0, MEM_RELEASE))
        return fail("XENON_VM FAIL: duplicate release");
    xsdk_log_write("XENON_VM PASS: ABI reserve, commit, protect, decommit, recommit, release");
    return 0;
}

#ifndef JET2_INTEGRATED_PROBE
int main() { return run_virtual_memory_probe(); }
#endif
