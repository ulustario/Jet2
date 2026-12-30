#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace jet2::xbox360::graphics {
struct SceneState {
    std::uint8_t blendEnable=0,srcColour=1,dstColour=0,srcAlpha=1,dstAlpha=0,blendOp=0,writeMask=15;
    std::uint8_t depthEnable=1,depthWrite=1,depthFunc=1;
    std::uint8_t stencilEnable=0,stencilRead=255,stencilWrite=255,stencilFail=0,stencilDepthFail=0,stencilPass=0,stencilFunc=7;
    std::uint8_t wireframe=0,cull=0,topology=3;
    std::int32_t depthBias=0;
};
struct Quad { unsigned x0,y0,x1,y1;float z;std::array<std::uint8_t,4> bgra; bool transparent; };
constexpr Quad scene_quads[]={
    {16,8,48,40,0.2f,{0,255,0,255},false}, // verde vicino
    {8,16,40,48,0.6f,{0,0,255,255},false}, // rosso lontano: non sovrascrive il verde
    {24,24,56,56,0.1f,{255,0,0,128},true}, // blu 50%, senza scrittura depth
    {40,40,60,60,0.15f,{0,255,255,255},false}, // giallo: supera il blu che non ha scritto depth
};
constexpr unsigned scene_draws=sizeof(scene_quads)/sizeof(scene_quads[0]);
constexpr auto make_scene_vertices() {
    std::array<float,scene_draws*4*8> vertices{};
    unsigned at=0;
    for(const auto& q:scene_quads) {
        // ordine volutamente non sequenziale: BR, TL, BL, TR. Indici obbligatori.
        const unsigned xs[]={q.x1,q.x0,q.x0,q.x1},ys[]={q.y1,q.y0,q.y1,q.y0};
        for(unsigned j=0;j<4;++j) {
            vertices[at++]=float(xs[j])/32-1;
            vertices[at++]=float(ys[j])/32-1;
            vertices[at++]=q.z;vertices[at++]=1;
            vertices[at++]=q.bgra[2]/255.0f;vertices[at++]=q.bgra[1]/255.0f;
            vertices[at++]=q.bgra[0]/255.0f;vertices[at++]=q.bgra[3]/255.0f;
        }
    }
    return vertices;
}
constexpr std::uint32_t scene_indices[]={0,0,0,1,3,2,3,0,2}; // firstIndex=3, baseVertex variabile
constexpr std::array<std::uint8_t,4> scene_pixel(unsigned x,unsigned y,bool no_depth=false,bool wrong_write=false,bool no_blend=false) {
    std::array<std::uint8_t,4> pixel{0,0,0,255};
    float depth=1;
    for(const auto& q:scene_quads) {
        if(x<q.x0||x>=q.x1||y<q.y0||y>=q.y1)continue;
        if(!no_depth&&q.z>=depth)continue;
        if(q.transparent&&!no_blend) {
            for(unsigned c=0;c<3;++c)pixel[c]=std::uint8_t((q.bgra[c]*128+pixel[c]*127+127)/255);
        } else pixel=q.bgra;
        if(!q.transparent||wrong_write)depth=q.z;
    }
    return pixel;
}
struct GeometryVerdict { unsigned checked=0,errors=0; };
constexpr GeometryVerdict check_scene(const std::uint8_t* pixels,std::size_t bytes) {
    GeometryVerdict v{};
    if(!pixels||bytes!=64*64*4){v.errors=1;return v;}
    for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x) {
        // Evita i pixel al confine dei quad: non confondere rasterizzazione con depth e blend.
        bool edge=false;
        for(const auto& q:scene_quads) {
            const bool along_y=y+2>=q.y0&&y<q.y1+2;
            const bool along_x=x+2>=q.x0&&x<q.x1+2;
            if(along_y&&((x+2>=q.x0&&x<q.x0+2)||(x+2>=q.x1&&x<q.x1+2)))edge=true;
            if(along_x&&((y+2>=q.y0&&y<q.y0+2)||(y+2>=q.y1&&y<q.y1+2)))edge=true;
        }
        if(edge)continue;
        ++v.checked;
        const auto want=scene_pixel(x,y);
        const auto* p=pixels+(y*64+x)*4;
        bool wrong=false;
        for(unsigned c=0;c<4;++c){const int delta=int(p[c])-want[c];if(delta<-3||delta>3)wrong=true;}
        if(wrong)++v.errors;
    }
    return v;
}
}
