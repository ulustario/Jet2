#pragma once
#include "../gpu.h"
#include <cstdint>
namespace gpu {
Device* CreateXenosOffscreen(bool cpu_indices);
Device* CreateXenosDisplay(bool cpu_indices=false);
bool XenosScaledCopy(Device*,Texture* to,UINT dw,UINT dh,Texture* from,UINT sw,UINT sh);
// Solo per test del compositore con un Device offscreen Xenos.
bool XenosComposeOffscreenProbe(Device*,Texture* front,Texture* back,UINT width,UINT height);
// Contatori fisici del callback interrupt xsdk. Offscreen: false, nessun
// counter sintetico mascherato da hardware.
struct XenosPresentCounters {
    std::uint32_t vblanks=0,flips=0,missed=0,late=0,system_frames=0;
};
bool XenosReadPresentCounters(Device*,XenosPresentCounters&);
bool XenosWaitVBlank(Device*,std::uint32_t previous,std::uint32_t timeout_ms,XenosPresentCounters&);
}
