// XEX fisico, non un test di Xenia: osservare la vera uscita TV.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include <cstdio>
#include <vector>
#include <cstdint>
static gpu::Texture* pattern(gpu::Device* dev,unsigned width,unsigned height) {
    std::vector<std::uint8_t> pixels(width*height*4);
    // BGRA. Quattro quadranti non simmetrici, croce bianca e una banda
    // superiore gialla: riconoscibili se flip, swizzle o crop è errato.
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
        auto* p=pixels.data()+(y*width+x)*4;
        const bool right=x>=width/2,bottom=y>=height/2;
        if(!right&&!bottom){p[0]=0;p[1]=0;p[2]=255;}       // alto sx rosso
        else if(right&&!bottom){p[0]=0;p[1]=255;p[2]=0;}  // alto dx verde
        else if(!right&&bottom){p[0]=255;p[1]=0;p[2]=0;}  // basso sx blu
        else {p[0]=255;p[1]=0;p[2]=255;}                  // basso dx magenta
        if(y<8){p[0]=0;p[1]=255;p[2]=255;}                // solo in alto giallo
        if((x>=width/2-2&&x<width/2+2)||(y>=height/2-2&&y<height/2+2))
            p[0]=p[1]=p[2]=255;
        p[3]=255;
    }
    gpu::TextureDesc input{};input.width=width;input.height=height;
    const gpu::SubData data{pixels.data(),width*4,width*height*4};
    return dev->CreateTexture(input,&data);
}


int main() {
#ifdef JET2_XENOS_DISPLAY_SMOKE_EXPANDED
    constexpr bool expanded=true;
    const char* mode="expanded CPU";
#else
    constexpr bool expanded=false;
    const char* mode="native indexed";
#endif
    std::printf("XENON HARDWARE DISPLAY: start %s, expected physical 1280x720 FIFO\n",mode);
    auto* dev=gpu::CreateXenosDisplay(expanded);
    if(!dev){std::puts("XENON HARDWARE DISPLAY FAIL: WSI/renderer init");return 1;}
    std::printf("XENON HARDWARE DISPLAY: device %s\n",dev->Name());
    auto* texture=pattern(dev,320,180);
    auto* stock43=pattern(dev,320,240);
    if(!texture||!stock43){
        std::puts("XENON HARDWARE DISPLAY FAIL: pattern upload");
        if(texture)dev->Release(texture);
        if(stock43)dev->Release(stock43);
        delete dev;return 1;
    }
    std::puts("XENON HARDWARE DISPLAY: pattern uploaded");
    gpu::XenosPresentCounters before{},after{};
    if(!gpu::XenosReadPresentCounters(dev,before)){
        std::puts("XENON HARDWARE DISPLAY FAIL: physical counter");
        dev->Release(texture);dev->Release(stock43);delete dev;return 1;
    }
    // Almeno cinque secondi a refresh 60 Hz. Prima pieno schermo, poi
    // frame originale 4:3, aspect-fit 960x720 con pillarbox nero. Non misuriamo FPS.
    constexpr unsigned frames=360;
    for(unsigned frame=0;frame<frames;++frame) {
        const bool centred=frame>=frames/2;
        dev->EndFrame(centred?stock43:texture,centred?640:1280,centred?480:720);
        dev->Present();
        if(frame==0)std::puts("XENON HARDWARE DISPLAY: first acquire/fence/submit/present returned");
        if(frame==frames/2)std::puts("XENON HARDWARE DISPLAY: centred acquire/fence/submit/present returned");
    }
    // Present queues a flip. Verify completion in actual interrupt counters,
    // with finite wait, before closing the display.
    bool counted=gpu::XenosReadPresentCounters(dev,after);
    for(unsigned attempt=0;counted&&after.flips-before.flips<frames&&attempt<10;++attempt)
        counted=gpu::XenosWaitVBlank(dev,after.vblanks,100,after);
    const auto flipped=after.flips-before.flips;
    std::printf("XENON HARDWARE DISPLAY COUNTERS: vblanks=%u flips=%u missed=%u late=%u system=%u\n",
        after.vblanks-before.vblanks,flipped,after.missed-before.missed,after.late-before.late,
        after.system_frames-before.system_frames);
    dev->Release(texture);dev->Release(stock43);delete dev;
    if(!counted||flipped!=frames) {
        std::puts("XENON HARDWARE DISPLAY FAIL: real flip completion");return 1;
    }
    std::printf("XENON HARDWARE DISPLAY PRESENT PASS: frames=%u path=%s; visual verification required\n",frames,mode);
    return 0;
}
