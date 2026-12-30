#include "../../../host/xbox360/gpu_xenos.hpp"
#include "jet2_shader_pack_sample.h"
#include <cstdio>
#include <string>
#include <vector>
int main() {
    auto* dev=gpu::CreateXenosOffscreen(true);
    if(!dev){std::puts("XENON DEVICE FAIL: init");return 1;}
    unsigned errors=0;
    gpu::TextureDesc desc{};desc.width=64;desc.height=64;desc.target=true;
    auto* t=dev->CreateTexture(desc,nullptr);auto* copy=dev->CreateTexture(desc,nullptr);
    if(!t||!copy){std::puts("XENON DEVICE FAIL: target");return 1;}
    const float red[]{1,0,0,1},blue[]{0,0,1,1};
    dev->ClearColour(t,red,nullptr,0);
    RECT region{16,8,48,40};dev->ClearColour(t,blue,&region,1);
    dev->Copy(copy,t);
    std::vector<uint8_t> pixels;UINT w=0,h=0;
    if(!dev->Read(copy,pixels,w,h)||w!=64||h!=64||pixels.size()!=64*64*4)++errors;
    else for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
        const auto* p=pixels.data()+(y*w+x)*4;
        const bool b=x>=16&&x<48&&y>=8&&y<40;
        if(p[0]!=(b?255:0)||p[1]!=0||p[2]!=(b?0:255)||p[3]!=255)++errors;
    }
    const std::string vs(sample_vs,sizeof(sample_vs)),ps(sample_ps,sizeof(sample_ps));
    if(!dev->ShaderCached(gpu::STAGE_VERTEX,vs)||!dev->ShaderCached(gpu::STAGE_PIXEL,ps)||
       dev->ShaderCached(gpu::STAGE_VERTEX,"Not an uploaded shader")||
       !dev->CreateShader(gpu::STAGE_VERTEX,vs,1)||!dev->CreateShader(gpu::STAGE_PIXEL,ps,0))++errors;
    const float verts[]{-1,-1,0,1,0,1,0,1,1,-1,0,1};
    uint32_t indices[]{0,1,2};
    auto* g=dev->CreateGeometry(verts,16,3,indices,3);
    if(!g)++errors;else dev->Release(g);
    indices[2]=3;auto* bad=dev->CreateGeometry(verts,16,3,indices,3);
    if(bad){++errors;dev->Release(bad);}
    dev->Release(copy);dev->Release(t);delete dev;
    std::printf("XENON DEVICE: readback 4096 pixels plus real shader lookup and geometry errors=%u\n",errors);
    if(!errors)std::puts("XENON DEVICE PASS: gpu::Device resource operations");
    return errors?1:0;
}
