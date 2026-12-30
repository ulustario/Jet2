// Compositore stesso di EndFrame, senza swapchain finta.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include <cstdio>
#include <cstdlib>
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
    dev->Release(front);dev->Release(back);
    // Verifica ScaledCopy originale specializzato n=1,2,3,4, incluso
    // alpha=1 e numero di tap (pattern alternato ad alta frequenza).
    unsigned scale_errors=0,scale_pixels=0;
    for(unsigned n=1;n<=4;++n) {
        const unsigned sw=n==3?48:64,dw=sw/n;
        gpu::TextureDesc input{};input.width=input.height=sw;
        std::vector<uint8_t> src(sw*sw*4);
        for(unsigned y=0;y<sw;++y)for(unsigned x=0;x<sw;++x) {
            auto* p=src.data()+(y*sw+x)*4;const bool blue=(x+y)&1;
            p[0]=blue?255:0;p[1]=0;p[2]=blue?0:255;p[3]=50;
        }
        const gpu::SubData data{src.data(),sw*4,sw*sw*4};
        auto* from=dev->CreateTexture(input,&data);
        gpu::TextureDesc output{};output.width=output.height=dw;output.target=true;
        auto* to=dev->CreateTexture(output,nullptr);
        if(!from||!to||!gpu::XenosScaledCopy(dev,to,dw,dw,from,sw,sw)||
           !dev->Read(to,pixels,w,h)||w!=dw||h!=dw||pixels.size()!=dw*dw*4)++scale_errors;
        else for(unsigned y=0;y<dw;++y)for(unsigned x=0;x<dw;++x) {
            unsigned blue=0;
            for(unsigned dy=0;dy<n;++dy)for(unsigned dx=0;dx<n;++dx)blue+=((x*n+dx+y*n+dy)&1);
            const int b=int((blue*255u+n*n/2)/(n*n)),r=255-b;
            const auto* p=pixels.data()+(y*dw+x)*4;++scale_pixels;
            // Roundoff hardware massimo 1 livello sui canali interpolati.
            if(std::abs(int(p[0])-b)>1||p[1]!=0||std::abs(int(p[2])-r)>1||p[3]!=255)++scale_errors;
        }
        if(to)dev->Release(to);
        if(from)dev->Release(from);
    }
    std::printf("XENON SCALE checked=%u errors=%u\n",scale_pixels,scale_errors);
    if(!scale_errors)std::puts("XENON SCALE PASS: original ScaledCopy n1/n2/n3/n4");
    errors+=scale_errors;
    delete dev;
    std::printf("XENON COMPOSE checked=%u errors=%u\n",checked,errors);
    if(!errors)std::puts("XENON COMPOSE PASS: centred, bilinear, upright with black guard");
    return errors?1:0;
}
