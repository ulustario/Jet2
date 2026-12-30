#include "../../../src/JSRF/Files/Xbox360PlayerTexture.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main() {
    // Descrizione disallineata: BC1 8x8, livelli dichiarati fino a 1.
    std::array<std::uint8_t,73> raw{};
    auto data=raw.data()+1; Writer w(data,72);
    auto u=[&](std::size_t p,std::uint32_t x){assert(w.integer(p,Order::Little,x));};
    auto h=[&](std::size_t p,std::uint16_t x){assert(w.integer(p,Order::Little,x));};
    u(0,0x11223344);h(0x14,8);h(0x16,0);u(0x18,0x501);u(0x1C,4);
    for (unsigned i=0;i<40;++i) data[32+i]=static_cast<std::uint8_t>(i^0xA5);
    auto before=raw;
    PlayerTexturePlan p{};
    assert(player_texture_plan(data,72,p));
    assert(p.key==0x11223344 && p.width==8 && p.depth==0 && p.levels==2 && p.pixelBytes==40);
    assert(p.flags==0x01000501 && p.pixels==data+32 && raw==before);
    assert(p.pixels[0]==0xA5 && p.pixels[39]==(39^0xA5));
    assert(!player_texture_plan(data,71,p) && !player_texture_plan(data,31,p));
    u(0x1C,33);assert(!player_texture_plan(data,72,p));raw=before;
    h(0x14,6);assert(!player_texture_plan(data,72,p));raw=before;
    u(0x18,0x02000501);assert(!player_texture_plan(data,72,p));raw=before;
    h(0x16,4);assert(!player_texture_plan(data,72,p));raw=before;
    u(0,0);assert(!player_texture_plan(data,72,p));raw=before;
    // 4x4 RGBA32 richiede 64 byte (non scambia i byte pixel).
    std::array<std::uint8_t,96> rgba{};
    Writer r(rgba.data(),rgba.size());r.integer(0,Order::Little,std::uint32_t(9));
    r.integer(0x14,Order::Little,std::uint16_t(4));r.integer(0x16,Order::Little,std::uint16_t(4));
    r.integer(0x18,Order::Little,std::uint32_t(6));rgba[32]=0xAA;rgba[35]=0x55;
    assert(player_texture_plan(rgba.data(),rgba.size(),p) && p.pixelBytes==64 && p.depth==0 && p.pixels[0]==0xAA && p.pixels[3]==0x55);
    assert(!player_texture_plan(rgba.data(),rgba.size()-1,p));
    // Volume 2x2x2 16 bit, mip 1x1x1: 18 byte.
    r.integer(0x14,Order::Little,std::uint16_t(2));r.integer(0x16,Order::Little,std::uint16_t(2));
    r.integer(0x18,Order::Little,std::uint32_t(0x8402));r.integer(0x1C,Order::Little,std::uint32_t(2));
    assert(player_texture_plan(rgba.data(),50,p) && p.depth==2 && p.pixelBytes==18 && p.levels==2);
    assert(!player_texture_plan(rgba.data(),49,p));
    std::puts("Xbox360 Player.dat texture bounds/raw bytes PASS");
    return 0;
}
