#include "../../../src/JSRF/Files/Xbox360PlayerBin.hpp"
#include <cassert>
#include <cstdio>
#include <array>
using namespace jet2::xbox360::disc;
struct Vec { float x,y,z; };
struct Angles { short x,y,z; };
struct Bone { std::uint32_t channels; struct { Vec* translation; Angles* rotation; Vec* scale; } arrays; };
struct Motion { std::uint8_t channels,bones; short frames; Bone* keys; };
struct VK { std::uint32_t time; Vec value; };
struct SK { std::uint32_t time; int value; };
struct Path { VK *position,*target; SK *roll,*fov; std::uint32_t positionCount,targetCount,rollCount,fovCount; };
struct Cam { Path* path; std::uint32_t frames; short version; };
struct Stats { std::uint8_t bytes[player_stats_size]; };
struct Tables { std::uint8_t bytes[player_tables_size]; };
template<class T> T get(const void* p,std::size_t at) {
    T x{}; std::memcpy(&x,static_cast<const std::uint8_t*>(p)+at,sizeof x); return x;
}
int main() {
    constexpr std::size_t ssize=player_stats_size+0x24, tsize=player_tables_size+4;
    constexpr std::size_t s0=80,s1=s0+32+ssize,s2=s1+32+36,s3=s2+32+68,total=s3+32+tsize;
    std::array<std::uint8_t,total+1> raw{};
    auto data=raw.data()+1;
    Writer w(data,total);
    auto u=[&](std::size_t p,std::uint32_t x){assert(w.integer(p,Order::Little,x));};
    auto f=[&](std::size_t p,float x){assert(w.floating(p,Order::Little,x));};
    auto h=[&](std::size_t p,std::uint16_t x){assert(w.integer(p,Order::Little,x));};
    auto b=[&](std::size_t p,std::uint8_t x){assert(w.integer(p,Order::Little,x));};
    u(4,4);
    std::size_t sections[4]={s0,s1,s2,s3},payloads[4]={ssize,36,68,tsize};
    for (std::size_t i=0;i<4;++i) {
        auto at=16+i*16,base=sections[i];
        u(at,base);u(at+4,at+16);u(at+8,payloads[i]+32);
        u(base+4,1);u(base+16,32);u(base+24,payloads[i]);
    }
    constexpr auto st=s0+32,mo=s1+32,ca=s2+40,ta=s3+32;
    u(st,1234);f(st+8,-7.5f);u(st+0xB40,player_stats_size);u(st+0xB44,1);
    f(st+player_stats_size,42.f);u(st+player_stats_size+0x20,0x11223344);
    b(st+0xB58,1);b(st+0xB59,2);b(st+0xB5A,3);b(st+0xB5B,4);
    f(st+0x1328,-3.f);u(st+0x1334,5);f(st+0x1648,9.f);
    u(st+0x1648+0x44,0xA1B2C3D4); // padding deve restare LE/raw
    f(st+0x1648+0x50,11.f);u(st+0x1648+0x60,6);
    b(mo,1);b(mo+1,1);h(mo+2,1);u(mo+4,8);u(mo+8,1);u(mo+12,24);
    f(mo+24,1);f(mo+28,2);f(mo+32,3);
    u(ca,12);u(ca+4,3);h(ca+8,0x1C1);u(ca+12,44);u(ca+28,1);
    u(ca+44,100);f(ca+48,7);f(ca+52,8);f(ca+56,-9);
    u(ta,0xFFFFFFFE);u(ta+0x40,99);f(ta+0x300,-2.f);
    u(ta+0x900,7);u(ta+0x904,player_tables_size);u(ta+0x908,1);u(ta+0xAF0,1);
    b(ta+player_tables_size,11);b(ta+player_tables_size+1,12);b(ta+player_tables_size+2,13);b(ta+player_tables_size+3,14);
    auto snapshot=raw;
    Stats* stats=nullptr;Tables* tables=nullptr;Motion* motions[329]{};Cam* cameras[4]{};
    unsigned owned=0;
    void* built[4]{}; const void* src[4]{};
    auto own=[&](const void* origin,void* copy) { assert(owned<4);src[owned]=origin;built[owned++]=copy; };
    auto load=[&](){return load_player_bin<Motion,Bone,Vec,Angles,Cam,Path,VK,SK>(data,total,stats,tables,motions,cameras,own);};
    assert(load() && owned==4 && raw==snapshot);
    assert(src[0]==data+mo && src[1]==data+ca && src[2]==data+st && src[3]==data+ta);
    // Gli indirizzi nel blocco a 32 bit devono essere direttamente leggibili
    // dal consumatore. Sul PC wide gli offset restano relativi.
    const std::uint32_t statsBase=sizeof(void*)==4?static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stats)):0;
    const std::uint32_t tablesBase=sizeof(void*)==4?static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(tables)):0;
    assert(get<int>(stats,0)==1234 && get<float>(stats,8)==-7.5f && get<std::uint32_t>(stats,0xB40)==statsBase+player_stats_size);
    assert(get<float>(stats,player_stats_size)==42.f && get<std::uint32_t>(stats,player_stats_size+0x20)==0x11223344);
    auto sb=stats->bytes;assert(sb[0xB58]==1 && sb[0xB59]==2 && sb[0xB5A]==3 && sb[0xB5B]==4);
    assert(get<float>(stats,0x1328)==-3.f && get<std::uint32_t>(stats,0x1334)==5);
    assert(get<float>(stats,0x1648)==9.f && get<float>(stats,0x1648+0x50)==11.f);
    assert(sb[0x1648+0x44]==0xD4 && sb[0x1648+0x47]==0xA1); // padding raw
    assert(get<int>(tables,0)==-2 && get<float>(tables,0x300)==-2.f && get<std::uint32_t>(tables,0x904)==tablesBase+player_tables_size);
    auto tb=reinterpret_cast<const std::uint8_t*>(tables);assert(tb[player_tables_size]==11 && tb[player_tables_size+3]==14);
    assert(motions[0]->keys[0].arrays.translation[0].z==3.f && cameras[0]->path->position[0].value.z==9.f);
    if constexpr(sizeof(void*)==4) {
        assert(get<float*>(stats,0xB40)[0]==42.f);
        assert(get<std::uint8_t*>(tables,0x904)[3]==14);
    }
    // Prova anche su host la rilocazione PPC, con basi diverse e una
    // seconda lista vuota. I record inattivi e i quattro byte restano intatti.
    auto* player=copy_player_stats(data+st,ssize);
    auto* keys=copy_player_tables(data+ta,tsize);
    assert(player && keys);
    bind_player_offset(player+0xB40,0x10000000);
    assert(get<std::uint32_t>(player,0xB40)==0x10002D68);
    const std::uint32_t two=2, marker=0xFF00AABB;
    std::memcpy(keys+0xAF0,&two,sizeof two);
    std::memcpy(keys+0x924,&marker,sizeof marker);
    bind_player_tables(keys,0x20000000);
    assert(get<std::uint32_t>(keys,0x904)==0x20000AF4);
    assert(!get<std::uint32_t>(keys,0x914)&&get<std::uint32_t>(keys,0x924)==marker);
    assert(keys[player_tables_size]==11&&keys[player_tables_size+3]==14&&raw==snapshot);
    ::operator delete(player);
    ::operator delete(keys);
    assert(!load() && owned==4);
    for(auto p:built) ::operator delete(p);
    stats=nullptr;tables=nullptr;motions[0]=nullptr;cameras[0]=nullptr;owned=0;
    u(ta+0xAF0,32);assert(!load()&&!owned&&!stats&&!tables);raw=snapshot;
    u(st+0xB40,0x10);assert(!load()&&!owned);raw=snapshot;
    u(st+0xB44,0xFFFFFFFF);assert(!load()&&!owned);raw=snapshot;
    u(ta+0x904,0);assert(!load()&&!owned);raw=snapshot;
    u(ta+0x904,0xFFFFFFFC);assert(!load()&&!owned);raw=snapshot;
    u(ca+12,0xFFFFFFFF);assert(!load()&&!owned&&!motions[0]&&!stats);raw=snapshot;
    u(s3+24,player_tables_size-1);assert(!load()&&!owned);raw=snapshot;
    // La dimensione contiene davvero 13 parti: deve fallire il limite
    // del consumatore, non il range-check preesistente.
    std::array<std::uint8_t,player_stats_size+13*0x24> many{};
    Writer mw(many.data(),many.size());
    assert(mw.integer(0xB40,Order::Little,std::uint32_t(player_stats_size)));
    assert(mw.integer(0xB44,Order::Little,std::uint32_t(12)));
    auto* accepted=copy_player_stats(many.data(),many.size());assert(accepted);::operator delete(accepted);
    assert(mw.integer(0xB44,Order::Little,std::uint32_t(13)));
    assert(!copy_player_stats(many.data(),many.size()));
    std::puts("Xbox360 Player.bin stats/tables/animations PASS");
}
