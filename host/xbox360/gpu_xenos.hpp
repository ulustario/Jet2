#pragma once
#include "../gpu.h"
namespace gpu {
Device* CreateXenosOffscreen(bool cpu_indices);
Device* CreateXenosDisplay(bool cpu_indices=false);
bool XenosScaledCopy(Device*,Texture* to,UINT dw,UINT dh,Texture* from,UINT sw,UINT sh);
// Solo per test del compositore con un Device offscreen Xenos.
bool XenosComposeOffscreenProbe(Device*,Texture* front,Texture* back,UINT width,UINT height);
}
