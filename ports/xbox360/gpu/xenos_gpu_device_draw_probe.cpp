// Usa la stessa interfaccia gpu::Device usata da host/device.cpp.
#include "../../../host/xbox360/gpu_xenos.hpp"
#include "jet2_shader_pack_sample.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <vulkan4xenon.h>
int main() {
    auto* dev=gpu::CreateXenosOffscreen(true);
    if(!dev){std::puts("XENON DEVICE DRAW FAIL: init");return 1;}
    gpu::TextureDesc desc{};desc.width=desc.height=64;desc.target=true;
    auto* target=dev->CreateTexture(desc,nullptr);
    gpu::TextureDesc td{};td.width=td.height=4;
    uint8_t texels[64];for(unsigned i=0;i<16;++i){texels[i*4]=64;texels[i*4+1]=128;texels[i*4+2]=200;texels[i*4+3]=255;}
    gpu::SubData sub{texels,16,64};auto* texture=dev->CreateTexture(td,&sub);
    auto* vs=dev->CreateShader(gpu::STAGE_VERTEX,std::string(sample_vs,sizeof(sample_vs)),3);
    auto* ps=dev->CreateShader(gpu::STAGE_PIXEL,std::string(sample_ps,sizeof(sample_ps)),0);
    if(!target||!texture||!vs||!ps){std::puts("XENON DEVICE DRAW FAIL: resources");return 1;}
    constexpr float cyan[]{0,1,1,1};dev->ClearColour(target,cyan,nullptr,0);
    constexpr float vertices[]{
        -1,-1,0,1,0,0,0,0,
         1,-1,0,1,1,0,0,0,
         1, 1,0,1,1,1,0,0,
        -1, 1,0,1,0,1,0,0};
    constexpr uint32_t indices[]{0,1,2,0,2,3};
    auto* geometry=dev->CreateGeometry(vertices,32,4,indices,6);
    if(!geometry){std::puts("XENON DEVICE DRAW FAIL: geometry");return 1;}
    gpu::Draw draw{};draw.colour=target;draw.vertexShader=vs;draw.pixelShader=ps;
    draw.textures[0]=texture;draw.samplers[0].address[0]=draw.samplers[0].address[1]=gpu::ADDRESS_CLAMP;
    draw.viewport[2]=draw.viewport[3]=64;draw.state.topology=gpu::TOPOLOGY_TRIANGLES;draw.state.writeMask=15;
    draw.state.depthFunc=7;draw.state.stencilFunc=7;draw.state.srcColour=draw.state.srcAlpha=gpu::BLEND_ONE;
    const float tint1[]{.5f,.5f,1,1},tint2[]{1,1,.5f,1};
    draw.pixelConstantBytes=sizeof(tint1);draw.pixelConstants=tint1;draw.geometry=geometry;
    draw.scissor={8,8,56,56};dev->Submit(draw);
    // Percorso dinamico: stessi dati effettivi ma geometric buffer temporaneo.
    draw.geometry=nullptr;draw.vertices=vertices;draw.stride=32;draw.vertexCount=4;
    draw.indices=indices;draw.indexCount=6;draw.pixelConstants=tint2;
    draw.scissor={24,24,40,40};dev->Submit(draw);
    std::vector<uint8_t> pixels;UINT w=0,h=0;unsigned errors=0;
    if(!dev->Read(target,pixels,w,h)||w!=64||h!=64||pixels.size()!=64*64*4)++errors;
    else {
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
            const bool inner=x>=24&&x<40&&y>=24&&y<40;
            const bool outer=x>=8&&x<56&&y>=8&&y<56;
            const int expected[4]{inner?32:outer?64:255,inner?128:outer?64:255,inner?200:outer?100:0,255};
            const auto* p=pixels.data()+(y*w+x)*4;
            for(unsigned c=0;c<4;++c)if(std::abs(int(p[c])-expected[c])>1){++errors;break;}
        }
        if(auto* f=std::fopen("jet2_device_draw.ppm","wb")) {
            std::fprintf(f,"P6\n64 64\n255\n");
            for(unsigned i=0;i<64*64;++i) {
                const uint8_t rgb[]{pixels[i*4+2],pixels[i*4+1],pixels[i*4]};std::fwrite(rgb,1,3,f);
            }
            std::fclose(f);
        }
    }
    gpu::XenosReuseStats reuse{};
    if(!gpu::XenosReadReuseStats(dev,reuse)||reuse.pipeline_hits!=1||reuse.pipeline_misses!=1||reuse.pipeline_entries!=1||
       reuse.sampler_hits!=1||reuse.sampler_misses!=1||reuse.sampler_entries!=1||reuse.uniform_allocations!=1||
       reuse.uniform_retained_bytes!=256)++errors;
    std::printf("XENON DEVICE REUSE: pipeline hits=%llu misses=%llu sampler hits=%llu misses=%llu uniform_allocs=%llu bytes=%llu\n",
        static_cast<unsigned long long>(reuse.pipeline_hits),static_cast<unsigned long long>(reuse.pipeline_misses),
        static_cast<unsigned long long>(reuse.sampler_hits),static_cast<unsigned long long>(reuse.sampler_misses),
        static_cast<unsigned long long>(reuse.uniform_allocations),static_cast<unsigned long long>(reuse.uniform_retained_bytes));
    // Dopo l'oracolo originale, verifica che il cache non dipenda
    // dall'indirizzo sorgente e non riusi geometria mutata sullo stesso storage.
    float dynamic_vertices[32];uint32_t dynamic_indices[6];
    std::memcpy(dynamic_vertices,vertices,sizeof vertices);
    std::memcpy(dynamic_indices,indices,sizeof indices);
    draw.vertices=dynamic_vertices;draw.indices=dynamic_indices;draw.scissor={0,0,64,64};
    auto verify=[&](unsigned mode) {
        dev->ClearColour(target,cyan,nullptr,0);dev->Submit(draw);
        if(!dev->Read(target,pixels,w,h)||w!=64||h!=64||pixels.size()!=64*64*4){++errors;return;}
        for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x) {
            const bool inside=mode==0||(mode==1&&x<32);
            const int expected[4]{inside?32:255,inside?128:255,inside?200:0,255};
            const auto* p=pixels.data()+(y*64+x)*4;
            for(unsigned c=0;c<4;++c)if(std::abs(int(p[c])-expected[c])>1){++errors;break;}
        }
    };
    verify(0); // stesso contenuto, differente indirizzo: cache hit.
    dynamic_vertices[8]=dynamic_vertices[16]=0;
    verify(1); // stesso indirizzo, vertici cambiati: cache miss.
    std::memcpy(dynamic_vertices,vertices,sizeof vertices);
    std::memset(dynamic_indices,0,sizeof dynamic_indices);
    verify(2); // stessi vertici, indici degeneri: cache miss.
    std::memcpy(dynamic_indices,indices,sizeof indices);
    verify(0); // contenuto precedente ancora valido: cache hit.
    if(!gpu::XenosReadReuseStats(dev,reuse)||reuse.geometry_hits!=2||reuse.geometry_misses!=3||
       reuse.geometry_entries!=3||reuse.geometry_evictions||reuse.geometry_retained_bytes>(24u<<20))++errors;
    std::printf("XENON GEOMETRY CACHE: checked=16384 hits=%llu misses=%llu bytes=%llu entries=%u errors=%u\n",
        static_cast<unsigned long long>(reuse.geometry_hits),static_cast<unsigned long long>(reuse.geometry_misses),
        static_cast<unsigned long long>(reuse.geometry_retained_bytes),reuse.geometry_entries,errors);
    const auto counts=v4x_shader_counts();
    if(counts.compiled||counts.read)++errors;
    dev->Release(geometry);dev->Release(texture);dev->Release(target);delete dev;
    std::printf("XENON DEVICE DRAW: 4096 px, native shader runtime compiled=%u read=%u errors=%u\n",counts.compiled,counts.read,errors);
    if(!errors)std::puts("XENON DEVICE DRAW PASS: real gpu::Draw, material/texture/UBO and geometry");
    return errors?1:0;
}
