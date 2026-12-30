// Stencil dei veri Draw: come le ombre/spotlight originali, niente dati gioco.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include "jet2_shader_pack_sample.h"
#include <cstdio>
#include <string>
#include <vector>
int main() {
    auto* dev=gpu::CreateXenosOffscreen(true);
    if(!dev){std::puts("XENON STENCIL FAIL: init");return 1;}
    gpu::TextureDesc desc{};desc.width=desc.height=64;desc.target=true;
    auto* colour=dev->CreateTexture(desc,nullptr);
    auto dd=desc;dd.format=gpu::FORMAT_DEPTH;
    auto* depth=dev->CreateTexture(dd,nullptr);
    gpu::TextureDesc td{};td.width=td.height=4;
    uint8_t white[64];for(auto& b:white)b=255;
    const gpu::SubData sub{white,16,64};auto* tex=dev->CreateTexture(td,&sub);
    auto* vs=dev->CreateShader(gpu::STAGE_VERTEX,std::string(sample_vs,sizeof(sample_vs)),3);
    auto* ps=dev->CreateShader(gpu::STAGE_PIXEL,std::string(sample_ps,sizeof(sample_ps)),0);
    constexpr float vertices[]{
        -1,-1,0,1,0,0,0,0, 1,-1,0,1,1,0,0,0,
         1, 1,0,1,1,1,0,0,-1, 1,0,1,0,1,0,0};
    constexpr uint32_t indices[]{0,1,2,0,2,3};
    auto* geometry=dev->CreateGeometry(vertices,32,4,indices,6);
    if(!colour||!depth||!tex||!vs||!ps||!geometry){std::puts("XENON STENCIL FAIL: resources");return 1;}
    constexpr float black[]{0,0,0,1},red[]{1,0,0,1},blue[]{0,0,1,1},green[]{0,1,0,1};
    dev->ClearColour(colour,black,nullptr,0);
    dev->ClearDepth(depth,true,true,0.0f,0xA0);
    gpu::Draw d{};
    d.colour=colour;d.depth=depth;d.textures[0]=tex;d.vertexShader=vs;d.pixelShader=ps;d.geometry=geometry;
    d.viewport[2]=d.viewport[3]=64;d.samplers[0].address[0]=d.samplers[0].address[1]=gpu::ADDRESS_CLAMP;
    d.pixelConstantBytes=16;d.pixelConstants=red;
    d.state.topology=gpu::TOPOLOGY_TRIANGLES;d.state.srcColour=d.state.srcAlpha=gpu::BLEND_ONE;
    d.state.depthFunc=7;d.state.stencilEnable=1;d.state.stencilRead=0xff;
    // 0xA0 -> 0xAA solamente basso nibble e banda centrale.
    d.scissor={8,8,56,56};d.state.writeMask=0;d.state.stencilWrite=0x0f;d.stencilRef=0x5a;
    d.state.stencilFunc=7;d.state.stencilPass=gpu::STENCIL_REPLACE;
    dev->Submit(d);
    // Compare 0xAA con tutti bit: verifica preservazione alto nibble.
    d.scissor={0,0,64,64};d.state.writeMask=15;d.state.stencilWrite=0;
    d.stencilRef=0xaa;d.state.stencilFunc=2;d.state.stencilPass=gpu::STENCIL_KEEP;
    dev->Submit(d);
    d.state.stencilFunc=5;d.pixelConstants=blue;dev->Submit(d);
    // Stencil pass ma depth NEVER: modifica stencil via depthFailOp senza
    // scrivere colore o profondità. Rettangolo interno diventa 0x33.
    d.scissor={24,24,40,40};d.state.writeMask=0;d.state.depthEnable=1;d.state.depthFunc=0;
    d.state.stencilFunc=7;d.state.stencilWrite=0xff;d.stencilRef=0x33;
    d.state.stencilDepthFail=gpu::STENCIL_REPLACE;d.state.stencilPass=gpu::STENCIL_KEEP;
    dev->Submit(d);
    // Draw successivo usa solo bit bassi per riconoscere 0x33.
    d.scissor={0,0,64,64};d.state.writeMask=15;d.state.depthEnable=0;d.state.depthFunc=7;
    d.state.stencilFunc=2;d.state.stencilRead=0x0f;d.state.stencilWrite=0;
    d.stencilRef=3;d.state.stencilDepthFail=gpu::STENCIL_KEEP;d.pixelConstants=green;
    dev->Submit(d);
    std::vector<uint8_t> pixels;UINT w=0,h=0;unsigned errors=0;
    if(!dev->Read(colour,pixels,w,h)||w!=64||h!=64||pixels.size()!=64*64*4)++errors;
    else {
        for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x) {
            const bool inner=x>=24&&x<40&&y>=24&&y<40;
            const bool outer=x>=8&&x<56&&y>=8&&y<56;
            const auto* p=pixels.data()+(y*64+x)*4;
            if(p[0]!=(outer?0:255)||p[1]!=(inner?255:0)||p[2]!=(outer&&!inner?255:0)||p[3]!=255)++errors;
        }
        if(auto* f=std::fopen("jet2_device_stencil.ppm","wb")) {
            std::fprintf(f,"P6\n64 64\n255\n");
            for(unsigned i=0;i<64*64;++i) {
                const uint8_t rgb[]{pixels[i*4+2],pixels[i*4+1],pixels[i*4]};std::fwrite(rgb,1,3,f);
            }
            std::fclose(f);
        }
    }
    dev->Release(geometry);dev->Release(tex);dev->Release(depth);dev->Release(colour);delete dev;
    std::printf("XENON STENCIL checked=4096 errors=%u\n",errors);
    if(!errors)std::puts("XENON STENCIL PASS: masked stencil preserve, depthFailOp, colour guards");
    return errors?1:0;
}
