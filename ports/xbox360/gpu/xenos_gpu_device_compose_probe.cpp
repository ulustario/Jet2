// Compositore stesso di EndFrame, senza swapchain finta.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include <cstdio>
#include <vector>
int main() {
    auto* dev=gpu::CreateXenosOffscreen(true);
    if(!dev){std::puts("XENON COMPOSE FAIL init");return 1;}
    gpu::TextureDesc out{};out.width=out.height=64;out.target=true;
    auto* front=dev->CreateTexture(out,nullptr);
    gpu::TextureDesc in{};in.width=in.height=8;
    uint8_t bytes[8*8*4];
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x) {
        auto* p=bytes+(y*8+x)*4;
        p[0]=y<4?0:255;p[1]=0;p[2]=y<4?255:0;p[3]=255;
    }
    const gpu::SubData sub{bytes,32,256};
    auto* back=dev->CreateTexture(in,&sub);
    if(!front||!back||!gpu::XenosComposeOffscreenProbe(dev,front,back,48,32)){
        std::puts("XENON COMPOSE FAIL resources/draw");return 1;
    }
    std::vector<uint8_t> pixels;UINT w=0,h=0;unsigned errors=0,checked=0;
    if(!dev->Read(front,pixels,w,h)||w!=64||h!=64||pixels.size()!=64*64*4)++errors;
    else {
        for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x) {
            const bool inside=x>=8&&x<56&&y>=16&&y<48;
            // Vicino al confine tra due righe la bilineare mescola i colori.
            // Oracle verifica entrambi gli emisferi lontano dal confine e
            // TUTTA la guard band nera, inclusi angoli (nessun flip verticale).
            if(inside&&y>=29&&y<35)continue;
            ++checked;const uint8_t* p=pixels.data()+(y*64+x)*4;
            const int blue=inside&&y>=35?255:0,red=inside&&y<29?255:0;
            if(p[0]!=blue||p[1]!=0||p[2]!=red||p[3]!=255)++errors;
        }
        if(auto* f=std::fopen("jet2_device_compose.ppm","wb")) {
            std::fprintf(f,"P6\n64 64\n255\n");
            for(unsigned i=0;i<64*64;++i) {
                const uint8_t rgb[]{pixels[i*4+2],pixels[i*4+1],pixels[i*4]};std::fwrite(rgb,1,3,f);
            }
            std::fclose(f);
        }
    }
    dev->Release(front);dev->Release(back);delete dev;
    std::printf("XENON COMPOSE checked=%u errors=%u\n",checked,errors);
    if(!errors)std::puts("XENON COMPOSE PASS: centred, bilinear, upright with black guard");
    return errors?1:0;
}
