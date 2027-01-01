#include "live_sorted_mask.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
int main(){
    using namespace jet2_live_sorted;float eye[]{1,18,-34.101394653f},target[]{1,14,3.898605824f};
    const double tangent=0.765703499; // effettivo B58 Tan stock
    P p[2][4]{};float z[2]{};
    assert(project(eye,target,0,tangent,1.,p,z)&&sort_key(z[1])>sort_key(z[0]));
    assert(std::abs(p[0][0].x-345.471)<.1&&std::abs(p[0][0].y-304.859)<.1);
    // Draw only a synthetic test image; no pretending it is a guest capture.
    std::vector<uint8_t> good(W*H*4,0),reverse(W*H*4,0);
    for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x){
        const P at{double(x)+.5,double(y)+.5,0};auto* d=good.data()+4*(y*W+x);auto* e=reverse.data()+4*(y*W+x);
        bool a=jet2_live_floor::inset(p[0],at)>=0,b=jet2_live_floor::inset(p[1],at)>=0;
        if(b)d[2]=e[2]=farRed;
        if(a)d[0]=e[0]=nearBlue;
        if(a&&b){d[2]=redAfter;e[0]=redAfter;}
    }
    Result r{};assert(mask(good.data(),p,r));const auto expected=r;
    assert(!mask(reverse.data(),p,r));
    auto bad=good;bad[0]=nearBlue;assert(!mask(bad.data(),p,r));
    for(unsigned i=0;i<4;++i)p[1][i].z*=.5;
    assert(!mask(good.data(),p,r));
    std::printf("JET2_LIVE_SORTED_MASK_HOST PASS: near=%u far=%u overlap=%u minDepthGap=%.6f keys=%08x,%08x RGB=%d,0,%d\n",expected.nearOnly,expected.farOnly,expected.overlap,expected.minGap,sort_key(z[0]),sort_key(z[1]),redAfter,nearBlue);
}
