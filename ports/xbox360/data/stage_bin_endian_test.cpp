#include "../../../src/JSRF/Files/Xbox360StageBin.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
template<class T>T native(const void* p,std::size_t at){T x{};std::memcpy(&x,static_cast<const std::uint8_t*>(p)+at,sizeof x);return x;}
int main() {
    // Radice, collisione, griglia rail con percorso condiviso, regioni/oggetti/zone.
    constexpr std::size_t c=0xA0,r=c+232,v=r+8260,size=v+680;
    std::array<std::uint8_t,size+1> file{};
    auto raw=file.data()+1;Writer w(raw,size);
    auto u=[&](std::size_t p,std::uint32_t x){assert(w.integer(p,Order::Little,x));};
    auto f=[&](std::size_t p,float x){assert(w.floating(p,Order::Little,x));};
    u(0,c);u(8,r);u(12,8260);u(16,v);u(24,2);u(28,0);u(32,1);u(36,2);
    u(c,32);u(c+4,1);u(c+32+24,64);u(c+32+28,1);
    f(c+64,-1.5f);u(c+64+0x58,176);u(c+64+0x5C,3);u(c+64+0x60,224);u(c+64+0x64,1);
    f(c+176,4.0f);f(c+176+2*16+8,-7.5f);f(c+176+2*16+12,1.0f);u(c+224,0|(1<<10)|(2<<20));u(c+228,0x11223344);
    u(r,4);
    u(r+4,8196);u(r+8,1);u(r+12,8196);u(r+16,1);
    u(r+20,0xFFFFFFFF); // cell vuota con offset non definito: normalizzato a zero
    u(r+8196,8200);u(r+8200,8236);u(r+8204,1);u(r+8208,2);f(r+8236,-3.0f);
    u(v,12);u(v+4,20);u(v+8,1);u(v+12,360);u(v+16,1);
    constexpr auto reg=v+20;
    f(reg,1.25f);u(reg+0x90,0xFFFFFFFE);u(reg+0x94,0);
    u(reg+0x98,440);u(reg+0x9C,1);u(reg+0xAC,0xAABBCCDD);
    u(reg+0xF0,444);u(reg+0xF4,1);u(reg+0xF8,492);u(reg+0xFC,1);
    u(reg+0x108,556);u(reg+0x10C,0); // nessun light zone
    raw[reg+0x114]=0xAB;raw[reg+0x115]=0xCD;
    f(v+360,3.5f);u(v+360+0x40,1);u(v+360+0x44,2);
    u(v+440,0);f(v+444,-7.0f);raw[v+444+0x2C]=0x91;f(v+492,12.0f);
    raw[v+492+0x34]=0xC1;
    auto before=file;
    auto copy=copy_stage_bin(raw,size);assert(copy && before==file);
    assert(native<std::uint32_t>(copy,0)==c && native<std::uint32_t>(copy,24)==2);
    assert(native<float>(copy,c+64)==-1.5f && native<std::uint32_t>(copy,c+228)==0x11223344);
    assert(native<float>(copy,r+8236)==-3.0f && native<std::uint32_t>(copy,r+20)==0);
    assert(native<float>(copy,reg)==1.25f && native<std::uint32_t>(copy,reg+0x90)==0);
    assert(native<std::uint32_t>(copy,reg+0xAC)==0xAABBCCDD && copy[reg+0x114]==0xAB);
    assert(native<float>(copy,v+444)==-7.0f && copy[v+444+0x2C]==0x91 && copy[v+492+0x34]==0xC1);
    assert(native<float>(copy,c+216)==-7.5f&&native<float>(copy,c+220)==1.0f);
    ::operator delete(copy);
    // Il vecchio passo XYZ da 12 byte sovrappone il terzo vertice al triangolo.
    u(c+64+0x60,212);u(c+212,0|(1<<10)|(2<<20));u(c+216,0x41);
    assert(!copy_stage_bin(raw,size));file=before;
    u(c+224,3);assert(!copy_stage_bin(raw,size));file=before;
    for(unsigned q=0;q<6;++q){
        u(c+228,0x11223344|(3u<<(16+q*2)));
        assert(!copy_stage_bin(raw,size));file=before;
    }
    u(r+8200,0xFFFFFFFC);assert(!copy_stage_bin(raw,size));file=before;
    u(r+4,8197);assert(!copy_stage_bin(raw,size));file=before;
    u(reg+0x98,360);assert(!copy_stage_bin(raw,size));file=before; // overlap con oggetti
    u(v+360+0x40,2);assert(!copy_stage_bin(raw,size));file=before;
    u(v+440,1);assert(!copy_stage_bin(raw,size));file=before;
    u(8,c);assert(!copy_stage_bin(raw,size));file=before;
    assert(!copy_stage_bin(raw,v+555)); // palette/colour zone troncata
    std::puts("Xbox360 Stage.bin collision, shared rails and visuals PASS");
    return 0;
}
