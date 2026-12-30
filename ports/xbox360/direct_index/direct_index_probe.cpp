// Diagnosi SDK diretta: niente Vulkan4Xenon. Shader sintetici dei test SDK pinned.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "xsdk/gpu.h"
#include "xsdk/shader.h"
#include "xsdk/log.h"
#include "triangle_shaders.h"
#include "tiled_index.h"
namespace {
constexpr unsigned side=64;
constexpr unsigned stride=32;
constexpr std::uint32_t clear=0xff000000;
constexpr float vertices[][8] = {
    {0.5f,-0.5f,0,1,0,1,0,1}, {-0.5f,0.5f,0,1,0,1,0,1}, {-0.5f,-0.5f,0,1,0,1,0,1}, {0.5f,0.5f,0,1,0,1,0,1}
};
constexpr std::uint16_t indices16[]={1,3,2,3,0,2};
constexpr std::uint32_t indices32[]={1,3,2,3,0,2};
volatile std::uint32_t* upload(const void* data,unsigned bytes) {
    auto* mem=xsdk_gpu_alloc(bytes);
    if(!mem)return nullptr;
    // Come test_indexed.c: store a dword volatili, cache invalidate indirizzo effettivo.
    for(unsigned i=0;i<bytes/4;++i){
        std::uint32_t word;
        std::memcpy(&word,static_cast<const std::uint8_t*>(data)+i*4,4);
        mem[i]=word;
    }
#ifdef __powerpc__
    __asm__ volatile("sync" ::: "memory");
#endif
    xsdk_gpu_invalidate(xsdk_gpu_address(mem),bytes);
    return mem;
}
bool ok(NTSTATUS status,const char* where) {
    if(NT_SUCCESS(status))return true;
    xsdk_log_write("XENON_DIRECT_INDEX FAIL %s: %08X",where,unsigned(status));return false;
}
bool save_check(volatile const std::uint32_t* pixels,unsigned mode) {
    const char* names[]={"auto","uint16","uint32"};
    unsigned green=0,other=0,inside_errors=0;
    char path[80]{};std::snprintf(path,sizeof(path),"game:\\jet2_direct_%s.ppm",names[mode]);
    FILE* ppm=std::fopen(path,"wb");
    if(ppm)std::fprintf(ppm,"P6\n64 64\n255\n");
    for(unsigned y=0;y<side;++y) {
        std::uint8_t row[side*3]{};
        for(unsigned x=0;x<side;++x) {
            const auto v=pixels[tiled_index(x,y,side)];
            // Word CPU stored is BGRA bytes; SDK resolves exactly as test_triangle.c.
            const unsigned b=v>>24,g=v>>16&255,r=v>>8&255;
            row[x*3]=r;row[x*3+1]=g;row[x*3+2]=b;
            const bool is_green=r<=2&&b<=2&&g>=253;
            if(is_green)++green;else if(r||g||b)++other;
            if(mode>0&&x>=18&&x<46&&y>=18&&y<46&&!is_green)++inside_errors;
            if((x<14||x>=50||y<14||y>=50)&&is_green)++inside_errors;
        }
        if(ppm)std::fwrite(row,1,sizeof(row),ppm);
    }
    if(ppm)std::fclose(ppm);
    xsdk_log_write("XENON_DIRECT_INDEX %s: green=%u other=%u errors=%u",names[mode],green,other,inside_errors);
    return other==0&&inside_errors==0&&(mode==0?green>=440&&green<=560:green>=960&&green<=1088);
}
}
int main() {
    if(!ok(xsdk_gpu_open(),"gpu open"))return 1;
    XsdkShader vs{},ps{};
    bool good=ok(xsdk_shader_load(&vs,triangle_vertex_shader,sizeof triangle_vertex_shader),"vertex shader")&&
        ok(xsdk_shader_load(&ps,triangle_pixel_shader,sizeof triangle_pixel_shader),"pixel shader");
    XsdkVertexElement layout[2]{};
    layout[0].usage=XSDK_USAGE_POSITION;layout[0].format=XSDK_VERTEX_FLOAT4;
    layout[1].usage=XSDK_USAGE_COLOR;layout[1].format=XSDK_VERTEX_FLOAT4;layout[1].offset_bytes=16;
    constexpr std::uint32_t strides[]={stride};
    good=good&&ok(xsdk_shader_set_vertex_layout(&vs,layout,2,strides),"vertex layout");
    auto* vbo=upload(vertices,sizeof(vertices));
    auto* ibo16=upload(indices16,sizeof(indices16));
    auto* ibo32=upload(indices32,sizeof(indices32));
    auto* readback=xsdk_gpu_alloc(xsdk_gpu_resolve_bytes(side,side));
    good=good&&vbo&&ibo16&&ibo32&&readback;
    if(good) {
        const auto address=xsdk_gpu_address(readback);
        xsdk_gpu_set_target(side,side);
        xsdk_gpu_resolve(address,side,side,clear);
        if(!ok(xsdk_gpu_wait(xsdk_gpu_fence(),1000),"initial clear"))return 1;
        for(unsigned mode=0;mode<3;++mode) {
            xsdk_gpu_set_target(side,side);
            xsdk_gpu_set_shaders(&vs,&ps);
            xsdk_gpu_set_vertices(0,xsdk_gpu_address(vbo),sizeof(vertices));
            if(mode==0)xsdk_gpu_draw(XSDK_PRIMITIVE_TRIANGLE_LIST,3);
            else xsdk_gpu_draw_indexed(XSDK_PRIMITIVE_TRIANGLE_LIST,
                xsdk_gpu_address(mode==1?ibo16:ibo32),6,mode==2);
            xsdk_gpu_resolve(address,side,side,clear);
            if(!ok(xsdk_gpu_wait(xsdk_gpu_fence(),1000),"draw wait"))return 1;
            good=save_check(readback,mode)&&good;
        }
    }
    // Dopo wait completato; title cleanup di xsdk in caso di errore.
    if(readback)xsdk_gpu_free(readback);
    if(ibo32)xsdk_gpu_free(ibo32);
    if(ibo16)xsdk_gpu_free(ibo16);
    if(vbo)xsdk_gpu_free(vbo);
    if(ps.microcode)xsdk_shader_free(&ps);
    if(vs.microcode)xsdk_shader_free(&vs);
    good=ok(xsdk_gpu_close(),"gpu close")&&good;
    if(good)xsdk_log_write("XENON_DIRECT_INDEX PASS: SDK native indexed uint16 and uint32");
    return good?0:1;
}
