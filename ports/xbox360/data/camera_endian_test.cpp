#include "../../../src/JSRF/Files/Xbox360Camera.hpp"
#include <cassert>
#include <cstdio>
#include <array>
using namespace jet2::xbox360::disc;
struct Vec { float x,y,z; };
struct VK { std::uint32_t time; Vec value; };
struct SK { std::uint32_t time; int value; };
struct Path { VK *position,*target; SK *roll,*fov; std::uint32_t positionCount,targetCount,rollCount,fovCount; };
struct Cam { Path* path; std::uint32_t frames; short version; };
int run_camera_endian_test() {
    // Inizia a +1 per obbligare letture disallineate, quattro array.
    std::array<std::uint8_t,117> file{};
    auto data=file.data()+1;
    Writer w(data,116);
    auto u=[&](std::size_t p,std::uint32_t a){assert(w.integer(p,Order::Little,a));};
    auto f=[&](std::size_t p,float a){assert(w.floating(p,Order::Little,a));};
    auto s=[&](std::size_t p,std::int32_t a){assert(w.integer(p,Order::Little,a));};
    auto make=[&](){
        u(0,12); u(4,90); assert(w.integer(8,Order::Little,std::uint16_t(0x1C1)));
        u(12,44);u(16,76);u(20,92);u(24,108);
        u(28,2);u(32,1);u(36,2);u(40,1);
        u(44,100);f(48,1);f(52,-2);f(56,3);
        u(60,103);f(64,4);f(68,5);f(72,-6);
        u(76,200);f(80,-7);f(84,8);f(88,9);
        u(92,100);s(96,-32768);u(100,109);s(104,12345);
        u(108,150);s(112,-42);
    };
    make();
    auto load=[&](std::size_t n=116){return build_camera_copy<Cam,Path,VK,SK>(data,n);};
    auto before=file;
    auto c=load(); assert(c && c->frames==90 && c->version==0x1C1);
    auto p=c->path;
    assert(p->positionCount==2 && p->targetCount==1 && p->rollCount==2 && p->fovCount==1);
    assert(p->position[0].time==100 && p->position[0].value.x==1 && p->position[0].value.y==-2 && p->position[0].value.z==-3);
    assert(p->position[1].time==103 && p->position[1].value.z==6);
    assert(p->target[0].value.x==-7 && p->target[0].value.z==-9);
    assert(p->roll[0].value==-32768 && p->roll[1].value==12345 && p->fov[0].value==-42);
    assert(file==before);
    assert(reinterpret_cast<std::uintptr_t>(p->position)%alignof(VK)==0);
    data[48]=0xFF; assert(p->position[0].value.x==1);
    ::operator delete(c); file=before;
    assert(!load(115)); // ultimo valore troncato
    assert(!load(11));
    u(12,20); assert(!load()); make(); // array sui metadati
    u(12,0xFFFFFFF0); assert(!load());make();
    u(28,0xFFFFFFFF); assert(!load());make();
    u(60,99); assert(!load());make(); // tempi non monotoni
    u(0,4); assert(!load());make();
    u(4,0); assert(!load());make();
    assert(w.integer(8,Order::Little,std::uint16_t(0x100))); assert(!load());make();
    u(16,0xFFFFFFFF);u(32,0); // target assente, offset irrilevante
    c=load(); assert(c && !c->path->target && !c->path->targetCount); ::operator delete(c);
    assert((!build_camera_copy<Cam,Path,VK,SK>(nullptr,116)));
    std::puts("Xbox360 camera endian PASS");
    return 0;
}
#ifndef JET2_INTEGRATED_CAMERA_TEST
int main() { return run_camera_endian_test(); }
#endif
