#include "live_player_visual_mask.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
int main(){
 using namespace jet2_live_visual;
 // Camera sintetica dietro al player: rotazione Y di pi, distanza 38;
 // due matrici con differenza di traslazione Y .125 e peso .5.
 const float bone0[16]={-1,0,0,0, 0,1,0,0, 0,0,-1,0, 0,-12,38,1};
 const float bone1[16]={-1,0,0,0, 0,1,0,0, 0,0,-1,0, 0,-11.875,38,1};
 Point tri[3];assert(project(bone0,bone1,0.75f,1,0,0,640,480,tri));
 assert(std::fabs(tri[0].x-336.8421f)<.001f&&std::fabs(tri[2].y-347.0877f)<.001f);
 std::vector<uint8_t> pixels(640*480*4,0);
 for(unsigned y=0;y<480;++y)for(unsigned x=0;x<640;++x){
     Point p{float(x)+0.5f,float(y)+0.5f};
     if(edge(tri[0],tri[1],p)>=0&&edge(tri[1],tri[2],p)>=0&&edge(tri[2],tri[0],p)>=0){
         auto* q=pixels.data()+(size_t(y)*640+x)*4;q[0]=255;q[2]=255;q[3]=255;
     }
 }
 Result r{};assert(mask(pixels.data(),640,480,tri,r));assert(r.interior>100&&r.errors==0&&r.outside==0);
 // La stessa immagine non deve accettare matrice osso1 diversa o marker fuori sagoma.
 Point wrong[3];float displaced[16];for(unsigned i=0;i<16;++i)displaced[i]=bone1[i];displaced[12]=8;
 assert(project(bone0,displaced,0.75f,1,0,0,640,480,wrong));assert(!mask(pixels.data(),640,480,wrong,r));
 pixels[0]=255;pixels[2]=255;assert(!mask(pixels.data(),640,480,tri,r)&&r.outside==1);
 pixels[0]=pixels[2]=0;for(auto& b:pixels)b=0;assert(!mask(pixels.data(),640,480,tri,r)&&r.errors==r.interior);
 std::puts("JET2_LIVE_PLAYER_VISUAL_MASK_HOST PASS: projected stock two-bone triangle, interior, displaced, extraneous and black rejection");
}
