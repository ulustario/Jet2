#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace jet2_live_visual {
struct Point {float x,y;};
constexpr float positions[3][3]={{-1.5f,0.2f,0.0f},{1.5f,0.2f,0.0f},{0.0f,2.4f,0.0f}};
inline float edge(Point a,Point b,Point p){return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
// Esattamente le due matrici di vista usate da g_layeredProgram08, peso .5.
// Da UpdateProjection: _11=1, _22=W/(H*pixelAspect), _34=Tan(FOV/2).
// Nessuna rilettura dei pixel per stimare o modificare la proiezione.
inline bool project(const float* bone0,const float* bone1,float tangent,float aspect,
                    int left,int top,int width,int height,Point (&out)[3]){
    if(!bone0||!bone1||!std::isfinite(tangent)||tangent<=0||
       !std::isfinite(aspect)||aspect<=0||width<=0||height<=0)return false;
    for(unsigned i=0;i<3;++i){
        float c[4]{};
        for(unsigned j=0;j<4;++j){
            c[j]=(bone0[12+j]+bone1[12+j])*0.5f;
            for(unsigned k=0;k<3;++k)c[j]+=positions[i][k]*(bone0[k*4+j]+bone1[k*4+j])*0.5f;
            if(!std::isfinite(c[j]))return false;
        }
        if(c[2]<1.0f||c[2]>5000.0f||std::fabs(c[3]-1)>0.001f)return false;
        const float k=width*0.5f/(tangent*c[2]);
        out[i]={left+width*0.5f+c[0]*k,top+height*0.5f-c[1]*k/aspect};
        if(!std::isfinite(out[i].x)||!std::isfinite(out[i].y)||
           out[i].x<left||out[i].x>left+width||out[i].y<top||out[i].y>top+height)return false;
    }
    return edge(out[0],out[1],out[2])>0; // CW framebuffer, stock body CULL_BACK
}
struct Result {unsigned interior=0,errors=0,marked=0,outside=0;};
// Margine geometrico fissato prima del target per subpixel/raster edge.
// Gli interni sono magenta puro; altri colori sono liberi (stage/HUD).
inline bool mask(const uint8_t* bgra,unsigned width,unsigned height,
                 const Point (&tri)[3],Result& result){
    result={};
    if(!bgra||width!=640||height!=480||edge(tri[0],tri[1],tri[2])<=0)return false;
    float length[3];
    for(unsigned i=0;i<3;++i){const Point a=tri[i],b=tri[(i+1)%3];
        length[i]=std::hypot(b.x-a.x,b.y-a.y);if(!std::isfinite(length[i])||length[i]<1)return false;}
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
        const Point p{float(x)+0.5f,float(y)+0.5f};
        bool inner=true,near=true;
        for(unsigned i=0;i<3;++i){const float d=edge(tri[i],tri[(i+1)%3],p)/length[i];inner&=d>=2.0f;near&=d>=-2.0f;}
        const uint8_t* q=bgra+(size_t(y)*width+x)*4;
        const bool mark=q[2]>=247&&q[1]<=8&&q[0]>=247;
        if(inner){++result.interior;if(!mark)++result.errors;}
        if(mark){++result.marked;if(!near)++result.outside;}
    }
    return result.interior>=16&&result.errors==0&&result.marked>=result.interior&&result.outside==0;
}
}
