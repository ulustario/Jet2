#include "../../../host/xbox360/xsdk_pages.hpp"
#include "xsdk/log.h"
#include <cstdint>

using namespace jet2::xbox360;
static XsdkPageProvider provider;
static PageArena32<XsdkPageProvider> arena(provider);
static int fail(const char* reason) { xsdk_log_write(reason); return 1; }

int run_page_probe() {
    static_assert(sizeof(void*) == 4, "Il programma deve essere PPC32");
    static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__, "Il programma deve essere big endian");
    // Una dimensione non multipla verifica l'arrotondamento come nel VirtualAlloc del port.
    const auto a = arena.take(0x10001);
    if (!a || (a & 0xFFFF) || arena.run_bytes(a) != 0x20000) return fail("XENON_MEM FAIL: allocation A");
    const auto b = arena.take(1);
    if (!b || (b & 0xFFFF) || b == a || arena.run_bytes(b) != 0x10000) return fail("XENON_MEM FAIL: allocation B");
    auto* p = reinterpret_cast<volatile std::uint8_t*>(a);
    auto* q = reinterpret_cast<volatile std::uint8_t*>(b);
    if (p[0] != 0 || p[0x1FFFF] != 0 || q[0] != 0) return fail("XENON_MEM FAIL: zeroed pages");
    p[0] = 0x34; p[0xFFFF] = 0x5C; p[0x1FFFF] = 0x96; q[0] = 0xBE;
    if (p[0] != 0x34 || p[0xFFFF] != 0x5C || p[0x1FFFF] != 0x96 || q[0] != 0xBE) return fail("XENON_MEM FAIL: writes");
    if (!arena.owns(a + 0x1FFFF) || arena.give(a + 0x10000)) return fail("XENON_MEM FAIL: interior address");
    if (!arena.give(a) || arena.owns(a) || arena.owns(a + 0x1FFFF) || arena.give(a)) return fail("XENON_MEM FAIL: release A");
    if (!arena.owns(b) || q[0] != 0xBE) return fail("XENON_MEM FAIL: B corrupted");
    if (!arena.give(b) || arena.owns(b) || arena.give(b)) return fail("XENON_MEM FAIL: release B");
    const auto c = arena.take(0x10000);
    if (!c) return fail("XENON_MEM FAIL: reallocate");
    auto* r = reinterpret_cast<volatile std::uint8_t*>(c);
    if (r[0] != 0 || r[0xFFFF] != 0) return fail("XENON_MEM FAIL: zeroed reuse");
    if (!arena.give(c)) return fail("XENON_MEM FAIL: release C");
    xsdk_log_write("XENON_MEM PASS: mapped pages, alignment, zeroes, reads/writes, release");
    return 0;
}

#ifndef JET2_INTEGRATED_PROBE
int main() { return run_page_probe(); }
#endif
