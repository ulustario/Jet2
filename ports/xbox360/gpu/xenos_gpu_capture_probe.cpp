// Verifica EndFrame/Present senza WSI, solo dati sintetici e lettura selezionata.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include <cstdio>
#include <cstdint>
#include <vector>
int main() {
    if(gpu::CreateXenosOffscreenCapture(true,1921,1080))return 1;
    auto* dev=gpu::CreateXenosOffscreenCapture(true,64,64);
    if(!dev){std::puts("XENON CAPTURE FAIL init");return 1;}
    unsigned errors=0,checked=0;UINT w=0,h=0;
    std::vector<uint8_t> pixels;
    gpu::XenosPresentCounters native{};
    if(gpu::XenosReadPresentCounters(dev,native)||gpu::XenosCaptureFrame(dev)!=0||
       gpu::XenosReadCapturedFrame(dev,1,pixels,w,h))++errors;
    gpu::TextureDesc input{};input.width=8;input.height=4;
    uint8_t bytes[8*4*4];
    for(unsigned y=0;y<4;++y)for(unsigned x=0;x<8;++x) {
        auto* p=bytes+(y*8+x)*4;p[0]=y<2?0:255;p[1]=0;p[2]=y<2?255:0;p[3]=255;
    }
    const gpu::SubData sub{bytes,32,128};
    auto* back=dev->CreateTexture(input,&sub);
    if(!back){delete dev;std::puts("XENON CAPTURE FAIL texture");return 1;}
    dev->SetVSync(false);
    dev->EndFrame(back,8,4);
    // Present una sola volta conclude il frame; nessuno scanout fisico.
    if(gpu::XenosCaptureFrame(dev)!=0||gpu::XenosReadCapturedFrame(dev,1,pixels,w,h))++errors;
    dev->Present();dev->Present();
    if(gpu::XenosCaptureFrame(dev)!=1||!gpu::XenosReadCapturedFrame(dev,1,pixels,w,h)||w!=64||h!=64||pixels.size()!=64u*64u*4u)++errors;
    else {
        for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x) {
            const bool inside=y>=16&&y<48;
            // Confine bilineare, manteniamo la guard band nera intera.
            if(inside&&y>=26&&y<38)continue;
            const auto* p=pixels.data()+4*(y*64+x);
            const int red=inside&&y<26?255:0,blue=inside&&y>=38?255:0;
            if(p[0]!=blue||p[1]||p[2]!=red||p[3]!=255)++errors;
            ++checked;
        }
    }
    if(gpu::XenosReadCapturedFrame(dev,2,pixels,w,h)||!pixels.empty()||w||h)++errors;
    dev->Release(back);
    // Resize invalida il frame precedente ma non riavvia il seriale.
    dev->Resize(48,32);
    if(gpu::XenosCaptureFrame(dev)!=0||gpu::XenosReadCapturedFrame(dev,1,pixels,w,h))++errors;
    input.width=input.height=4;
    uint8_t green[4*4*4];for(unsigned n=0;n<16;++n){green[4*n]=0;green[4*n+1]=255;green[4*n+2]=0;green[4*n+3]=255;}
    const gpu::SubData green_sub{green,16,64};
    back=dev->CreateTexture(input,&green_sub);
    if(!back){delete dev;std::puts("XENON CAPTURE FAIL green texture");return 1;}
    dev->EndFrame(back,4,4);dev->Present();
    uint64_t hash=UINT64_C(0xcbf29ce484222325);
    bool wrote=false;
    if(gpu::XenosCaptureFrame(dev)!=2||!gpu::XenosReadCapturedFrame(dev,2,pixels,w,h)||w!=48||h!=32||pixels.size()!=48u*32u*4u)++errors;
    else {
        for(unsigned y=0;y<32;++y)for(unsigned x=0;x<48;++x) {
            const auto* p=pixels.data()+4*(y*48+x);
            if(p[0]||p[1]!=(x>=8&&x<40?255:0)||p[2]||p[3]!=255)++errors;
            for(unsigned b=0;b<4;++b)hash=(hash^p[b])*UINT64_C(0x100000001b3);
            ++checked;
        }
        // Un solo frame selezionato, immagine originale procedurale.
        if(auto* f=std::fopen("jet2_capture_frame_2.ppm","wb")) {
            wrote=std::fprintf(f,"P6\n48 32\n255\n")>0;
            for(unsigned n=0;n<48*32&&wrote;++n) {
                const uint8_t rgb[]{pixels[4*n+2],pixels[4*n+1],pixels[4*n]};
                wrote=std::fwrite(rgb,1,3,f)==3;
            }
            wrote=std::fclose(f)==0&&wrote;
        }
    }
    if(!wrote||gpu::XenosReadPresentCounters(dev,native)||gpu::XenosReadCapturedFrame(dev,1,pixels,w,h))++errors;
    dev->Release(back);delete dev;
    std::printf("XENON CAPTURE frames=2 checked=%u errors=%u ppm=%u hash=%016llx\n",checked,errors,unsigned(wrote),static_cast<unsigned long long>(hash));
    if(!errors)std::puts("XENON CAPTURE PASS: actual EndFrame composition and selected frame serial, no WSI");
    return errors?1:0;
}
