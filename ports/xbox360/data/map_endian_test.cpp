#include "../../../src/JSRF/Files/Xbox360Map.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
template<class T>T native(const void* p,std::size_t at){T x{};std::memcpy(&x,static_cast<const std::uint8_t*>(p)+at,sizeof x);return x;}
int main() {
    // Tabelle con layout ricostruito dai consumer reali.
    std::array<std::uint8_t,24*7*4+1> chars{};
    Writer cw(chars.data()+1,chars.size()-1);
    cw.floating(0,Order::Little,1.25f);cw.floating(4,Order::Little,-2.5f);
    auto copy=copy_map_table(0,0,chars.data()+1,chars.size()-1);
    assert(copy&&native<float>(copy,0)==1.25f&&native<float>(copy,4)==-2.5f);::operator delete(copy);
    assert(!copy_map_table(0,0,chars.data()+1,chars.size()-5));
    std::array<std::uint8_t,39*16> menu{};
    Writer mw(menu.data(),menu.size());
    for(unsigned i=0;i<39;++i){mw.integer(i*16+4,Order::Little,std::int32_t(i%14));mw.integer(i*16+8,Order::Little,std::int32_t(-5));mw.integer(i*16+12,Order::Little,std::int32_t(8));}
    copy=copy_map_table(0,6,menu.data(),menu.size());
    assert(copy&&native<int>(copy,8)==-5&&native<int>(copy,38*16+4)==10);::operator delete(copy);
    mw.integer(4,Order::Little,std::int32_t(14));assert(!copy_map_table(0,6,menu.data(),menu.size()));
    assert(!copy_map_table(0,7,menu.data(),menu.size()));
    // .bin: chiavi con un hole, una motion, path table con due slot vuoti.
    constexpr std::size_t ka=64,ma=ka+56,ta=ma+40,sz=ta+64+45*12;
    std::array<std::uint8_t,sz+1> bin{};auto b=bin.data()+1;Writer w(b,sz);
    auto u=[&](std::size_t at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,3);u(16,ka);u(20,32);u(24,56);u(32,ma);u(36,48);u(40,40);u(48,ta);u(56,64+45*12);
    u(ka+4,2);u(ka+16,48);u(ka+20,32);u(ka+24,8);u(ka+48,1);u(ka+52,0x11223344);
    u(ma+4,1);u(ma+16,32);u(ma+24,8);
    u(ta+4,3);u(ta+20,32);u(ta+36,48);u(ta+48,64);u(ta+56,45*12);
    w.floating(ta+64,Order::Little,-7.0f);
    auto before=bin;
    MapPlan p{};
    assert(map_plan(b,sz,true,p)&&p.groups.size()==3&&bin==before);
    assert(p.groups[0].entries.size()==2&&!p.groups[0].entries[1].data);
    assert(p.groups[2].entries.size()==3&&!p.groups[2].entries[0].data&&!p.groups[2].entries[1].data);
    auto path=p.groups[2].entries[2];
    copy=copy_map_table(1,2,path.data,path.size);assert(copy&&native<float>(copy,0)==-7.0f);::operator delete(copy);
    assert(!copy_map_table(1,2,path.data,path.size-12));
    auto keys=copy_player_part_keys(p.groups[0].entries[0].data,8);assert(keys&&keys[1]==0x11223344);::operator delete(keys);
    u(ka+20,16);assert(!map_plan(b,sz,true,p));bin=before;
    u(ka+48,2);assert(!map_plan(b,sz,true,p));bin=before;
    assert(!map_plan(b,sz-1,true,p));
    // .dat: texture BC1 e un modello, entrambi con slot vuoto successivo.
    constexpr std::size_t t=48,model=t+48+40,n=model+48+144;
    std::array<std::uint8_t,n+1> dat{};auto d=dat.data()+1;Writer dw(d,n);
    auto du=[&](std::size_t at,std::uint32_t x){assert(dw.integer(at,Order::Little,x));};
    du(4,2);du(16,t);du(20,32);du(24,88);du(32,model);du(40,192);
    du(t+4,2);du(t+16,48);du(t+20,32);du(t+24,40);
    du(t+48,0x1337);dw.integer(t+48+0x14,Order::Little,std::uint16_t(4));du(t+48+0x18,0x101);
    d[t+48+32]=0xAA;
    du(model+4,2);du(model+16,48);du(model+20,32);du(model+24,144);
    du(model+48+4,1);
    assert(map_plan(d,n,false,p)&&p.groups[0].entries.size()==2&&p.groups[1].entries.size()==2);
    assert(p.groups[0].entries[0].data[32]==0xAA&&!p.groups[0].entries[1].data);
    copy=copy_model_section(p.groups[1].entries[0].data,p.groups[1].entries[0].size);assert(copy);::operator delete(copy);
    du(t+24,39);assert(!map_plan(d,n,false,p));
    std::puts("Xbox360 Map.bin/Map.dat bounded tables, path, model/texture slots PASS");
}
