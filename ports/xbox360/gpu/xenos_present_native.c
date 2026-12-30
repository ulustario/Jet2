#include "xenos_present_native.h"
#include <xsdk/present.h>
#include <xsdk/thread.h>

void jet2_xenos_native_present_counters(uint32_t counters[5]) {
    XsdkPresentStats s = {0};
    xsdk_present_stats(&s);
    counters[0] = s.vblanks;
    counters[1] = s.flips;
    counters[2] = s.missed;
    counters[3] = s.late;
    counters[4] = s.system_frames;
}
int jet2_xenos_native_sleep_one_ms(void) {
    return NT_SUCCESS(xsdk_thread_sleep(1)) ? 1 : 0;
}
