#pragma once
#include "../gpu.h"
#include <cstdint>
namespace gpu {
Device* CreateXenosOffscreen(bool cpu_indices);
Device* CreateXenosDisplay(bool cpu_indices=false);
// Cattura offscreen esplicita: richiede pack DISPLAY/present, ma non apre
// WSI. EndFrame compone realmente; Present conclude il frame catturato.
// Una sola texture conservata, nessun archivio/PPM automatico. Il caller
// legge il seriale selezionato prima del prossimo EndFrame/Resize.
Device* CreateXenosOffscreenCapture(bool cpu_indices,UINT width,UINT height);
std::uint64_t XenosCaptureFrame(Device*);
bool XenosReadCapturedFrame(Device*,std::uint64_t serial,std::vector<uint8_t>& pixels,UINT& width,UINT& height);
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
// Contatori diagnostici, solo per Device delle factory Xenos. Retention
// limitata per oggetti e due buffer uniform; non misura frame rate.
struct XenosReuseStats {
    std::uint64_t pipeline_hits=0,pipeline_misses=0,pipeline_evictions=0;
    std::uint64_t sampler_hits=0,sampler_misses=0,sampler_evictions=0;
    std::uint64_t uniform_allocations=0,uniform_retained_bytes=0;
    std::uint32_t pipeline_entries=0,sampler_entries=0;
    std::uint64_t geometry_hits=0,geometry_misses=0,geometry_evictions=0,geometry_retained_bytes=0;
    std::uint32_t geometry_entries=0;
};
bool XenosReadReuseStats(Device*,XenosReuseStats&);
}
