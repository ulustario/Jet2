// Tenere xsdk/kernel.h fuori dalle TU con XTL: HANDLE nativo non è Win32.
#ifdef JET2_CORE_HOST
#include <cstdio>
extern "C" void jet2_core_log(const char* message) { std::puts(message); }
#else
#include "xsdk/log.h"
extern "C" void jet2_core_log(const char* message) { xsdk_log_write(message); }
#endif
