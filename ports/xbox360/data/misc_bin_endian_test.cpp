#include "../../../src/JSRF/Files/Xbox360MiscBin.hpp"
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

int main() {
    // Radice: due sottosezioni. Ogni offset è relativo al suo container.
    std::array<std::uint8_t,217> file{};
    auto raw=file.data()+1;
    Writer w(raw,216);
    auto u=[&](std::size_t p,std::uint32_t a){assert(w.integer(p,Order::Little,a));};
    auto f=[&](std::size_t p,float a){assert(w.floating(p,Order::Little,a));};
    auto h=[&](std::size_t p,std::uint16_t a){assert(w.integer(p,Order::Little,a));};
    auto b=[&](std::size_t p,std::uint8_t a){assert(w.integer(p,Order::Little,a));};
    u(4,2); u(16,48);u(20,32);u(24,68);u(32,116);u(40,100);
    // Motion: header 8, un record BoneKeys 16, un vettore 12.
    u(48+4,1);u(48+16,32);u(48+24,36);
    constexpr std::size_t mo=80;
    b(mo,1);b(mo+1,1);h(mo+2,1);u(mo+4,8);u(mo+8,1);u(mo+12,24);
    f(mo+24,1);f(mo+28,-2);f(mo+32,3);
    // Camera: 8 byte di prefisso, header 12, path 32, vettore 16.
    u(116+4,1);u(116+16,32);u(116+24,68);
    constexpr std::size_t ca=156;
    u(ca,12);u(ca+4,3);h(ca+8,0x1C1);u(ca+12,44);u(ca+28,1);
    u(ca+44,100);f(ca+48,7);f(ca+52,8);f(ca+56,-9);
    auto snapshot=file;
    Motion* motions[9]{}; Cam* cameras[5]{};
    unsigned owned=0;
    const void* origin[2]{}; void* built[2]{};
    auto own=[&](const void* at,void* copy) { assert(owned<2); origin[owned]=at; built[owned++]=copy; };
    auto load=[&](std::size_t n=216) {return load_misc_animations<Motion,Bone,Vec,Angles,Cam,Path,VK,SK>(raw,n,motions,cameras,own);};
    assert(load() && owned==2);
    assert(origin[0]==raw+mo && origin[1]==raw+ca);
    assert(motions[0] && motions[0]->keys[0].arrays.translation[0].y==-2);
    assert(cameras[0] && cameras[0]->path->position[0].value.z==9);
    assert(!motions[1] && !cameras[1] && file==snapshot);
    assert(!load() && owned==2); // non registra duplicati
    for(auto p:built) ::operator delete(p);
    motions[0]=nullptr;cameras[0]=nullptr;owned=0;
    assert(!load(215) && !owned);
    u(ca+12,0xFFFFFFFF); assert(!load() && !owned && !motions[0] && !cameras[0]); file=snapshot;
    u(116+24,7);assert(!load() && !owned);file=snapshot; // prefisso troncato
    u(116+16,0xFFFFFFF0);assert(!load() && !owned);file=snapshot;
    u(20,16);assert(!load() && !owned);file=snapshot; // catena ricorsiva
    // Campo offset del canale assente del file: non dereferenziare.
    u(40,0); // nessun camera record
    assert(load() && owned==1 && motions[0] && !cameras[0]); ::operator delete(built[0]);
    std::puts("Xbox360 Misc.bin bounded transaction PASS");
}
