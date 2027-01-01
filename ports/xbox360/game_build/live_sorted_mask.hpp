#pragma once
#include "live_floor_mask.hpp"
#include <cstring>
namespace jet2_live_sorted {
using jet2_live_floor::P;
using jet2_live_floor::W;
using jet2_live_floor::H;
constexpr double vertices[4][3]={{-3,-2.5,0},{-3,2.5,0},{3,2.5,0},{3,-2.5,0}};
constexpr double translations[2][3]={{6,12,-2},{6,12,4}};
constexpr float radius=4;
inline bool project(const float* eye,const float* target,unsigned roll,double tangent,double aspect,P (&out)[2][4],float (&depth)[2]){
    if(!eye||!target||roll)return false;
    const double dx=double(target[0])-eye[0],dy=double(target[1])-eye[1],dz=double(target[2])-eye[2];
    const double horizontal=std::hypot(dx,dz),distance=std::hypot(horizontal,dy);
    if(!(horizontal>1&&distance>1)||!std::isfinite(distance))return false;
    const double right[]={dz/horizontal,0,-dx/horizontal},forward[]={dx/distance,dy/distance,dz/distance};
    const double up[]={-dx*dy/(distance*horizontal),horizontal/distance,-dz*dy/(distance*horizontal)};
    for(unsigned i=0;i<2;++i){
        double centreZ=0;for(unsigned k=0;k<3;++k)centreZ+=(translations[i][k]-eye[k])*forward[k];
        depth[i]=float(centreZ);
        for(unsigned j=0;j<4;++j){
            double x=0,y=0,z=0;
            for(unsigned k=0;k<3;++k){const double v=translations[i][k]+vertices[j][k]-eye[k];x+=v*right[k];y+=v*up[k];z+=v*forward[k];}
            if(!jet2_live_floor::screen(x,y,z,tangent,aspect,out[i][j]))return false;
        }
        if(!jet2_live_floor::winding(out[i]))return false;
    }
    return depth[1]>depth[0]&&depth[0]>0; // file near first, stage sort must reverse
}
inline uint32_t sort_key(float depth){
    const float back=depth+radius;uint32_t key=0;std::memcpy(&key,&back,4);
    return key|0x80000000u; // source positive-camera-depth branch
}
struct Result{unsigned nearOnly=0,farOnly=0,overlap=0,errors=0,outside=0;double minGap=1e30;};
// BC2 explicit alpha nibble8 gives byte136. SrcAlpha/InvSrcAlpha on black:
// far red=(136,0,0); near blue=(0,0,136); far then near=(63,0,136).
constexpr int farRed=136,nearBlue=136,redAfter=(136*119+127)/255;
inline bool color(const uint8_t* v,unsigned kind){
    int expected[3]{kind==1?0:nearBlue,0,kind==0?0:kind==1?farRed:redAfter};
    return std::abs(int(v[0])-expected[0])<=2&&std::abs(int(v[1])-expected[1])<=2&&std::abs(int(v[2])-expected[2])<=2;
}
inline bool mask(const uint8_t* raw,const P (&p)[2][4],Result& r){
    r={};r.minGap=1e30;
    if(!raw||!jet2_live_floor::winding(p[0])||!jet2_live_floor::winding(p[1]))return false;
    const jet2_live_floor::Edges<4> near(p[0]),far(p[1]);
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        const P pix{double(x)+.5,double(y)+.5,0};const uint8_t* v=raw+(size_t(y)*W+x)*4;
        const double a=near.at(pix),b=far.at(pix);
        if(a>=2&&b>=2){
            double zn=0,zf=0;if(!jet2_live_floor::floor_depth(p[0],pix,zn)||!jet2_live_floor::floor_depth(p[1],pix,zf)||zf-zn<=.005){++r.errors;continue;}
            r.minGap=std::min(r.minGap,zf-zn);++r.overlap;if(!color(v,2))++r.errors;
        }else if(a>=2&&b<-2){++r.nearOnly;if(!color(v,0))++r.errors;}
        else if(b>=2&&a<-2){++r.farOnly;if(!color(v,1))++r.errors;}
        if((color(v,0)&&a<-2)||(color(v,1)&&b<-2)||(color(v,2)&&(a<-2||b<-2)))++r.outside;
    }
    return r.nearOnly>=64&&r.farOnly>=64&&r.overlap>=128&&!r.errors&&!r.outside;
}
}
