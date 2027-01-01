#include "live_floor_mask.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
int main(){
    using namespace jet2_live_floor;P f[2][4]{};
    // Camera stock B56: PlaceBehindPlayer eye/target, FOV horizontal.
    float eye[]{1,18,-39},target[]{1,14,-1};const double tangent=std::tan(double(0x3555>>1)*6.283185307179586/65536);
    assert(project_floor(eye,target,0,tangent,1.,f));
    assert(std::abs(f[0][0].x-205.25)<.1&&std::abs(f[0][0].y-426.86)<.1);
    // Actual B56 CPU shader trace of the independent body (x,y,clip W).
    P actor[]={{335.813782,384.042755,30.352814/tangent},{304.189697,383.999359,30.359823/tangent},{319.999908,361.664062,30.179970/tangent}};
    std::vector<uint8_t> pixels(W*H*4,0);
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        P p{double(x)+.5,double(y)+.5,0};auto* d=pixels.data()+4*(y*W+x);
        if(inset(f[0],p)>=0){d[0]=255;d[1]=255;}
        if(inset(f[1],p)>=0){d[0]=0;d[1]=255;d[2]=255;}
        if(inset(actor,p)>=0){d[0]=255;d[1]=0;d[2]=255;}
    }
    Result r{};assert(mask(pixels.data(),f,actor,r));auto good=r;
    // Negative: incorrectly rendered floor over the actor.
    auto bad=pixels;bool replaced=false;
    for(unsigned y=0;y<H&&!replaced;++y)for(unsigned x=0;x<W&&!replaced;++x){
        P p{double(x)+.5,double(y)+.5,0};
        if(inset(actor,p)>=2&&inset(f[1],p)>=2){auto*d=bad.data()+4*(y*W+x);d[0]=0;d[1]=d[2]=255;replaced=true;}
    }
    assert(replaced&&!mask(bad.data(),f,actor,r));
    // Negative: wrong depth model, even if color happens to match.
    P moved[3];for(unsigned i=0;i<3;++i){moved[i]=actor[i];moved[i].z*=2;}
    assert(!mask(pixels.data(),f,moved,r));
    // Negative: stray cyan outside floor and entirely black image.
    bad=pixels;bad[0]=bad[1]=255;assert(!mask(bad.data(),f,actor,r));
    std::fill(bad.begin(),bad.end(),0);assert(!mask(bad.data(),f,actor,r));
    // Natural later camera may clip the near floor edge: no NaN or winding reversal.
    eye[2]=-32;target[2]=6;assert(project_floor(eye,target,0,tangent,1.,f));
    std::printf("JET2_LIVE_FLOOR_MASK_HOST PASS: floor %u/%u body %u covered %u depth separation %.3f, negative color/depth/black\n",good.floor[0],good.floor[1],good.body,good.covered,good.minSeparation);
}
