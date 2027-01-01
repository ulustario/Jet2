#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <algorithm>
namespace jet2_live_floor {
struct P{double x,y,z;}; // pixel coordinates and positive camera-space depth
constexpr double world[2][4][3]={
    {{-8,0,-8},{-8,0,8},{0,0,8},{0,0,-8}},
    {{0,0,-8},{0,0,8},{8,0,8},{8,0,-8}}};
constexpr double body[3][3]={{-1.5,.2,0},{1.5,.2,0},{0,2.4,0}};
constexpr unsigned W=640,H=480;
inline double edge(P a,P b,P p){return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
template<unsigned N> inline bool winding(const P (&a)[N]){
    for (unsigned i=0;i<N;++i){
        const P p=a[i],q=a[(i+1)%N],r=a[(i+2)%N];
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||p.z<=1||p.z>=5000||
           std::hypot(q.x-p.x,q.y-p.y)<=1||edge(p,q,r)<=1)return false;
    }
    return true;
}
inline bool screen(double x,double y,double z,double tangent,double aspect,P& out){
    if(!std::isfinite(tangent)||tangent<=0||!std::isfinite(aspect)||aspect<=0||z<=1||z>=5000)return false;
    const double k=W*.5/(tangent*z);out={W*.5+x*k,H*.5-y*k/aspect,z};
    return std::isfinite(out.x)&&std::isfinite(out.y);
}
// PlayerCamera::DrawListDefault, LookAt stock (horizontal branch, yaw then pitch).
// For this floor fixture roll is naturally zero: no slope or camera event.
inline bool project_floor(const float* eye,const float* target,unsigned roll,double tangent,double aspect,P (&out)[2][4]){
    if(!eye||!target||roll)return false;
    const double dx=double(target[0])-eye[0],dy=double(target[1])-eye[1],dz=double(target[2])-eye[2];
    const double horizontal=std::hypot(dx,dz),distance=std::hypot(horizontal,dy);
    if(!(horizontal>1&&distance>1)||!std::isfinite(distance))return false;
    const double right[]={dz/horizontal,0,-dx/horizontal};
    const double forward[]={dx/distance,dy/distance,dz/distance};
    const double up[]={-dx*dy/(distance*horizontal),horizontal/distance,-dz*dy/(distance*horizontal)};
    for(unsigned i=0;i<2;++i){
        for(unsigned j=0;j<4;++j){
            double v[3]{};for(unsigned k=0;k<3;++k)v[k]=world[i][j][k]-eye[k];
            double x=0,y=0,z=0;
            for(unsigned k=0;k<3;++k){x+=v[k]*right[k];y+=v[k]*up[k];z+=v[k]*forward[k];}
            if(!screen(x,y,z,tangent,aspect,out[i][j]))return false;
        }
        if(!winding(out[i]))return false;
    }
    return true; // projected quads may partially exit viewport: mask clips to W/H
}
// Exact original layered body geometry with two .5 weights. This is separate
// from stock draw code and independently retains Z for perspective depth.
inline bool project_body(const float* b0,const float* b1,double tangent,double aspect,P (&out)[3]){
    if(!b0||!b1)return false;
    for(unsigned i=0;i<3;++i){
        double c[4]{};for(unsigned j=0;j<4;++j){
            c[j]=(double(b0[12+j])+b1[12+j])*.5;
            for(unsigned k=0;k<3;++k)c[j]+=body[i][k]*(double(b0[k*4+j])+b1[k*4+j])*.5;
            if(!std::isfinite(c[j]))return false;
        }
        if(std::abs(c[3]-1)>0.001||!screen(c[0],c[1],c[2],tangent,aspect,out[i]))return false;
    }
    return winding(out);
}
template<unsigned N> struct Edges{
    const P (&poly)[N];double length[N]{};
    explicit Edges(const P (&a)[N]):poly(a){
        for(unsigned i=0;i<N;++i)length[i]=std::hypot(poly[(i+1)%N].x-poly[i].x,poly[(i+1)%N].y-poly[i].y);
    }
    double at(P p)const{
        double v=1e30;for(unsigned i=0;i<N;++i)v=std::min(v,edge(poly[i],poly[(i+1)%N],p)/length[i]);
        return v;
    }
};
template<unsigned N> inline double inset(const P (&poly)[N],P p){
    double v=1e30;
    for(unsigned i=0;i<N;++i){const P a=poly[i],b=poly[(i+1)%N];v=std::min(v,edge(a,b,p)/std::hypot(b.x-a.x,b.y-a.y));}
    return v;
}
inline bool depth(P a,P b,P c,P p,double& z){
    const double area=edge(a,b,c);
    if(area<=1)return false;
    const double w0=edge(b,c,p)/area,w1=edge(c,a,p)/area,w2=edge(a,b,p)/area;
    if(std::min({w0,w1,w2}) < -1e-8)return false;
    const double inv=w0/a.z+w1/b.z+w2/c.z;
    if(inv<=0||!std::isfinite(inv))return false;
    z=1/inv;return true;
}
inline bool floor_depth(const P (&f)[4],P p,double& z){
    return depth(f[0],f[1],f[2],p,z)||depth(f[0],f[2],f[3],p,z);
}
struct Result{unsigned floor[2]{},covered=0,errors=0,outside=0,body=0;double minSeparation=1e30;};
inline bool color(const uint8_t* p,unsigned id){
    // BGRA: cyan, yellow, magenta. No threshold derived from actual image.
    return id==0?(p[0]>=247&&p[1]>=247&&p[2]<=8):
           id==1?(p[0]<=8&&p[1]>=247&&p[2]>=247):
                 (p[0]>=247&&p[1]<=8&&p[2]>=247);
}
inline bool mask(const uint8_t* raw,const P (&floor)[2][4],const P (&actor)[3],Result& r){
    r={};r.minSeparation=1e30;
    if(!raw||!winding(floor[0])||!winding(floor[1])||!winding(actor))return false;
    const Edges<4> f0(floor[0]),f1(floor[1]);const Edges<3> actorEdges(actor);
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        const P p{double(x)+.5,double(y)+.5,0};const uint8_t* pixel=raw+(size_t(y)*W+x)*4;
        const double a=actorEdges.at(p),d[]={f0.at(p),f1.at(p)};
        if(a>=2){++r.body;if(!color(pixel,2))++r.errors;}
        for(unsigned i=0;i<2;++i){
            if(color(pixel,i)&&d[i]<-2)++r.outside;
            if(d[i]<2)continue;
            if(a<-2){++r.floor[i];if(!color(pixel,i))++r.errors;}
            else if(a>=2){
                double fa=0,pa=0;
                if(!floor_depth(floor[i],p,fa)||!depth(actor[0],actor[1],actor[2],p,pa)||fa-pa<=.005){++r.errors;continue;}
                r.minSeparation=std::min(r.minSeparation,fa-pa);++r.covered;
                if(!color(pixel,2))++r.errors;
            }
        }
        if(color(pixel,2)&&a<-2)++r.outside;
    }
    return r.floor[0]>=100&&r.floor[1]>=100&&r.body>=16&&r.covered>=8&&!r.errors&&!r.outside;
}
}
