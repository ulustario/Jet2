#include "texture_pixels.hpp"
using namespace jet2::xbox360::graphics;
constexpr auto fixture=texture_fixture();
static_assert(fixture[2]==255 && fixture[3]==64);
static_assert(fixture[256]==0 && fixture[257]==0xf8);
static_assert(fixture[256+24+4]==0xff); // BC1 blocco trasparente
static_assert(fixture[512]==0x33 && fixture[520]==0 && fixture[521]==0xf8);
static_assert(fixture[768]==50 && fixture[784]==100);
constexpr auto sample(unsigned format,bool swap=false,bool alpha=false) {
    std::array<std::uint8_t,frame_side*frame_side*4> image{};
    for(unsigned y=0;y<64;++y) for(unsigned x=0;x<64;++x) {
        const bool inside=x>=8&&x<56&&y>=8&&y<56;
        auto* p=image.data()+(y*64+x)*4;
        const auto want=inside?texture_colour(format,(y>=32?2:0)+(x>=32?1:0)):Pixel{0,0,0,255};
        p[0]=want[swap?2:0];p[1]=want[1];p[2]=want[swap?0:2];p[3]=alpha?255:want[3];
    } return image;
}
constexpr auto bgra=sample(0),bc1=sample(1),bc2=sample(2),bc3=sample(3);
constexpr auto swapped=sample(0,true),opaque_bc1=sample(1,false,true);
constexpr auto opaque_bc2=sample(2,false,true),opaque_bc3=sample(3,false,true);
static_assert(check_texture(0,bgra.data(),bgra.size()).errors==0);
static_assert(check_texture(1,bc1.data(),bc1.size()).errors==0);
static_assert(check_texture(2,bc2.data(),bc2.size()).errors==0);
static_assert(check_texture(3,bc3.data(),bc3.size()).errors==0);
static_assert(check_texture(0,swapped.data(),swapped.size()).errors>0);
static_assert(check_texture(1,opaque_bc1.data(),opaque_bc1.size()).errors>0);
static_assert(check_texture(2,opaque_bc2.data(),opaque_bc2.size()).errors>0);
static_assert(check_texture(3,opaque_bc3.data(),opaque_bc3.size()).errors>0);
static_assert(check_texture(0,bgra.data(),bgra.size()-1).errors>0);
constexpr auto scaled_sample() {
    auto image=sample(0);
    for(auto i=0u;i<image.size();i+=4) {
        image[i]=std::uint8_t((image[i]+2)/4);image[i+2]=std::uint8_t((image[i+2]+1)/2);
    }
    return image;
}
constexpr auto scaled=scaled_sample();
static_assert(check_texture(0,scaled.data(),scaled.size(),true).errors==0);
static_assert(check_texture(0,bgra.data(),bgra.size(),true).errors>0);
int main(){return 0;}
