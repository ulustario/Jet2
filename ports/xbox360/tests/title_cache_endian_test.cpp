#include "../../../src/JSRF/Files/Xbox360Cache.hpp"
#include "../../../src/JSRF/Files/Xbox360Demo.hpp"
#include "../../../src/JSRF/Files/Xbox360Camera.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
struct Vec {float x,y,z;};
struct VK {std::uint32_t time;Vec value;};
struct SK {std::uint32_t time;int value;};
struct Path {VK *position,*target;SK *roll,*fov;std::uint32_t positionCount,targetCount,rollCount,fovCount;};
struct Cam {Path* path;std::uint32_t frames;short version;};
int main(){
    std::array<std::uint8_t,65> cache{};auto c=cache.data()+1;Writer cw(c,64);
    auto cu=[&](std::size_t o,std::uint32_t x){assert(cw.integer(o,Order::Little,x));};
    cu(0,2);cu(4,8);cu(8,16);cu(12,40);
    std::memcpy(c+16,"D:\\Media\\A.dat",sizeof("D:\\Media\\A.dat"));std::memcpy(c+40,"a:\\MEDIA\\B.dat",sizeof("a:\\MEDIA\\B.dat"));
    CachePathPlan paths{};assert(cache_path_plan(c,64,paths)&&paths.paths.size()==2&&paths.paths[1]==40);
    auto saved=cache;cu(0,257);assert(!cache_path_plan(c,64,paths));cache=saved;
    cu(12,10);assert(!cache_path_plan(c,64,paths));cache=saved;
    std::memcpy(c+40,"D:\\Media\\..\\x",sizeof("D:\\Media\\..\\x"));assert(!cache_path_plan(c,64,paths));cache=saved;
    assert(!cache_path_plan(c,42,paths));
    std::uint32_t row[8]{};
    assert(cache_done(row,0)&&!cache_done(row,1)&&!cache_done(row,257));
    for(auto &x:row)x=0xFFFFFFFF;
    assert(cache_done(row,256));row[7]&=~0x80000000u;assert(cache_done(row,255)&&!cache_done(row,256));
    // Demo: un entry, giocatore replay con due run WORD e una camera animata.
    constexpr std::size_t player=52,stream=104,camera=120,key=168,total=228;
    std::array<std::uint8_t,total+1> file{};auto raw=file.data()+1;Writer w(raw,total);
    auto u=[&](std::size_t at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    auto h=[&](std::size_t at,std::uint16_t x){assert(w.integer(at,Order::Little,x));};
    auto f=[&](std::size_t at,float x){assert(w.floating(at,Order::Little,x));};
    u(0,1);u(4,0x00000304);u(8,1);u(24,5);u(28,player);u(44,camera);u(48,1);
    u(player,1);u(player+44,52);f(player+8,2.0f);
    h(stream,2);h(stream+2,0x1234);h(stream+4,0x5678);h(stream+6,0xABCD);
    h(stream+8,0x8003);h(stream+10,1);
    u(camera,5);u(camera+12,key);f(camera+16,3.0f);
    u(key,12);u(key+4,5);h(key+8,0x1C1);u(key+12,44);u(key+28,1);
    u(key+44,0);f(key+48,1.0f);f(key+52,-2.0f);f(key+56,3.0f);
    DemoPlan p{};auto before=file;
    assert(demo_plan(raw,total,p)&&p.entries.size()==1&&p.players.size()==1&&p.keys.size()==1&&file==before);
    assert(p.mission==0x304&&p.chars[0]==1&&p.players[0].size==68);
    // Il formato LE sul disco codifica chapter=3, mission=4; su PPC il
    // DWORD native ha byte[1]==0, ma i campi numerici non cambiano.
    assert(raw[5]==3&&raw[4]==4);
    std::array<std::uint8_t,4> nativeBE{}; Writer be(nativeBE.data(),nativeBE.size());
    assert(be.integer(0,Order::Big,p.mission)&&nativeBE[1]==0);
    assert(demo_mission_chapter(p.mission)==3&&(p.mission&0xFFu)==4);
    static_assert(demo_mission_chapter(0xABCD0304u)==3,"chapter is byte 1 of LE disk code");

    std::uint16_t input[8]{};assert(demo_input_to_native(raw+stream,16,input));
    assert(input[0]==2&&input[1]==0x1234&&input[2]==0x5678&&input[3]==0xABCD&&input[4]==0x8003);
    auto cam=build_camera_copy<Cam,Path,VK,SK>(raw+key,p.keys[0].size);
    assert(cam&&cam->path->position[0].value.z==-3.0f);::operator delete(cam);
    h(stream+8,3);assert(!demo_plan(raw,total,p));file=before;
    h(stream,0);assert(!demo_plan(raw,total,p));file=before;
    u(player+44,0);assert(!demo_plan(raw,total,p));file=before;
    u(camera+12,camera);assert(!demo_plan(raw,total,p));file=before;
    assert(!demo_plan(raw,key+11,p));
    std::puts("Xbox360 cache bounded paths/bitmap and demo replay/camera PASS");
}
