#include "runtime_checks.hpp"
#include "xsdk/log.h"
int run_sys_runtime_probe() {
    static_assert(sizeof(void*) == 4, "Il programma deve essere PPC32");
    static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__, "Il programma deve essere big endian");
    if (const auto* error = jet2::xbox360::runtime_probe::run()) {
        xsdk_log_write("XENON_SYS FAIL: %s", error);
        return 1;
    }
    xsdk_log_write("XENON_SYS PASS: monotonic wait, recursive lock, pthread stack, park/resume, join");
    return 0;
}
#ifndef JET2_INTEGRATED_PROBE
int main() {
    for (int i = 0; i < 5; ++i) if (run_sys_runtime_probe() != 0) return 1;
    xsdk_log_write("XENON_SYS STABILITY PASS: five consecutive sessions");
    return 0;
}
#endif
