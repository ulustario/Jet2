#include "../../../host/texture_bytes.h"
#include <array>
#ifdef JET2_XENON_TEXTURE_BYTES
#include "xsdk/log.h"
#endif
#include <cstdio>
using namespace texture_bytes;
constexpr bool sample(unsigned format,std::array<std::uint8_t,4> src,std::uint32_t expected) {
    std::array<std::uint8_t,6> out{0xa5,0xa5,0xa5,0xa5,0xa5,0xa5};
    return convert(format,src.data(),src.size(),out.data()+1,4,1)&&le32(out.data()+1)==expected &&
        out[0]==0xa5&&out[5]==0xa5;
}
static_assert(sample(0x00,{0x42,0,0,0},0xff424242));
static_assert(sample(0x01,{0x42,0,0,0},0x42424242));
static_assert(sample(0x19,{0x42,0,0,0},0x42ffffff));
static_assert(sample(0x02,{0x00,0xfc,0,0},0xffff0000));
static_assert(sample(0x03,{0x1f,0x00,0,0},0xff0000ff));
static_assert(sample(0x04,{0x21,0x43,0,0},0x44332211));
static_assert(sample(0x05,{0xe0,0x07,0,0},0xff00ff00));
static_assert(sample(0x06,{0x12,0x34,0x56,0x78},0x78563412));
static_assert(sample(0x07,{0x12,0x34,0x56,0x78},0xff563412));
static_assert(sample(0x1A,{0x12,0x34,0,0},0x34121212));
static_assert(sample(0x28,{0x12,0x34,0,0},0x34123412));
static_assert(sample(0x29,{0x12,0x34,0,0},0x12343412));
static_assert(sample(0x3A,{0x12,0x34,0x56,0x78},0x78123456));
static_assert(sample(0x3B,{0x12,0x34,0x56,0x78},0x12345678));
static_assert(sample(0x3C,{0x12,0x34,0x56,0x78},0x12785634));
static_assert(sample(0xff,{0,0,0,0},0xffff00ff));
constexpr bool yuv() {
    std::uint8_t src[]={0x00,16,128,235,128,0x00},out[9]{};
    return convert(0x24,src+1,4,out+1,8,2)&&le32(out+1)==0xff000000&&le32(out+5)==0xffffffff&&
        !convert(0x24,src+1,4,out+1,8,1)&&!convert(0x24,src+1,3,out+1,8,2)&&
        !convert(0x24,src+1,4,out+1,7,2);
}
static_assert(yuv());
constexpr std::uint8_t bc1[]={0,0xf8,0,0,0,0,0,0};
constexpr std::uint8_t bc1_alpha[]={0,0,0xff,0xff,0xff,0xff,0xff,0xff};
constexpr std::uint8_t bc2[]={255,255,255,255,255,255,255,255,0,0xf8,0,0,0,0,0,0};
constexpr std::uint8_t bc2_alpha[]={0,255,255,255,255,255,255,255,0,0xf8,0,0,0,0,0,0};
static_assert(solid(0x0C,bc1,8)&&!solid(0x0C,bc1_alpha,8)&&!solid(0x0C,bc1,7));
static_assert(solid(0x0E,bc2,16)&&!solid(0x0E,bc2_alpha,16)&&!solid(0x0F,bc2,16));
constexpr std::uint8_t opaque[]={1,2,3,255,5,6,7,255},transparent[]={1,2,3,0};
static_assert(solid(0x06,opaque,8)&&!solid(0x06,transparent,4));
constexpr std::uint8_t data[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19};
static_assert(hash(data+1,19,6)==0xc5029d3ed392b750ull);
int main(){
    std::vector<std::uint32_t> argb_pixels{0x78563412,0xff000000};
    std::vector<std::uint8_t> staging;
    auto* out=(const std::uint8_t*)native_argb_to_bgra(argb_pixels,staging);
    if(out[0]!=0x12||out[1]!=0x34||out[2]!=0x56||out[3]!=0x78)return 1;
    std::uint8_t dest[4]{};
    if(!convert_row(0x06,data+1,4,dest,4,1)||le32(dest)!=0x04030201)return 2;
#ifdef JET2_XENON_TEXTURE_BYTES
    xsdk_log_write("XENON_TEXTURE_BYTES PASS: Xbox LE rows, BGRA bytes, alpha solid, stable LE hash");
#else
    std::puts("PASS: Xbox LE rows, BGRA bytes, alpha solid, stable LE hash");
#endif
    return 0;
}
