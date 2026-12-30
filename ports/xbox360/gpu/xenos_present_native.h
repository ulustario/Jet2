#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Confine ABI: tipi scalari, nessun HANDLE o header SDK/Win32 condiviso. */
void jet2_xenos_native_present_counters(uint32_t counters[5]);
int jet2_xenos_native_sleep_one_ms(void);
#ifdef __cplusplus
}
#endif
