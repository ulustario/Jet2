#include "../../../src/JSRF/Files/Xbox360Section.hpp"
#include "../../../src/JSRF/Files/Xbox360Motion.hpp"
#include <cassert>
#include <cstdio>
#include <array>
using namespace jet2::xbox360::disc;
struct Vec { float x,y,z; };
struct Angles { short x,y,z; };
struct Bone { std::uint32_t channels; struct { Vec* translation; Angles* rotation; Vec* scale; } arrays; };
struct Motion { std::uint8_t channels,bones; short frames; Bone* keys; };

int run_section_motion_test() {
    // Una sezione reale secondo FileSection.hpp, con payload motion disallineato.
    std::array<std::uint8_t,133> file{};
    auto* section=file.data()+1;
    Writer w(section,132);
    assert(w.integer(4,Order::Little,std::uint32_t(2)));
    assert(w.integer(16,Order::Little,std::uint32_t(32)));
    assert(w.integer(20,Order::Little,std::uint32_t(116)));
    assert(w.integer(24,Order::Little,std::uint32_t(84)));
    auto* payload=section+32;
    Writer a(payload,84);
    assert(a.integer(0,Order::Little,std::uint8_t(0x15)));
    assert(a.integer(1,Order::Little,std::uint8_t(1)));
    assert(a.integer(2,Order::Little,std::uint16_t(2)));
    assert(a.integer(4,Order::Little,std::uint32_t(8)));
    assert(a.integer(8,Order::Little,std::uint32_t(0x15)));
    assert(a.integer(12,Order::Little,std::uint32_t(24)));
    assert(a.integer(16,Order::Little,std::uint32_t(48)));
    assert(a.integer(20,Order::Little,std::uint32_t(60)));
    for (int i=0;i<6;++i) {
        assert(a.floating(24+4*i,Order::Little,float(i)-2.5f));
        assert(a.integer(48+2*i,Order::Little,short(i-3)));
        assert(a.floating(60+4*i,Order::Little,float(i)+1.0f));
    }
    SectionCursor s;
    SectionEntry e{};
    assert(s.open(section,132) && s.remaining()==2);
    assert(s.next(e) && e.payload==payload && e.size==84);
    auto m=build_motion_copy<Motion,Bone,Vec,Angles>(e.payload,e.size);
    assert(m && m->bones==1 && m->frames==2 && m->channels==0x15 &&
        m->keys[0].channels==0x15 && m->keys[0].arrays.translation[1].x==0.5f &&
        m->keys[0].arrays.rotation[0].x==-3 && m->keys[0].arrays.rotation[1].z==2 &&
        m->keys[0].arrays.scale[1].z==6.0f && m->keys[32].channels==0);
    // Blocchi nativi indipendenti dall'input e allineati.
    assert(reinterpret_cast<std::uintptr_t>(m->keys[0].arrays.translation)%alignof(Vec)==0);
    assert(reinterpret_cast<std::uintptr_t>(m->keys[0].arrays.rotation)%alignof(Angles)==0);
    auto snapshot=file;
    payload[24]=0xFF;
    assert(m->keys[0].arrays.translation[0].x==-2.5f);
    file=snapshot;
    ::operator delete(m);
    assert(s.next(e) && e.payload==nullptr && e.size==0 && !s.next(e));
    assert(!s.open(section,131));
    assert(w.integer(20,Order::Little,std::uint32_t(16)) && !s.open(section,132));
    assert(w.integer(20,Order::Little,std::uint32_t(0xFFFFFFFC)) && !s.open(section,132));
    assert(w.integer(20,Order::Little,std::uint32_t(116)));
    assert(w.integer(24,Order::Little,std::uint32_t(0xFFFFFFFF)) && !s.open(section,132));
    assert(w.integer(24,Order::Little,std::uint32_t(84)));
    assert(!s.open(nullptr,132));
    assert((!build_motion_copy<Motion,Bone,Vec,Angles>(payload,83)));
    assert(a.integer(16,Order::Little,std::uint32_t(12)));
    assert((!build_motion_copy<Motion,Bone,Vec,Angles>(payload,84)));
    assert(a.integer(16,Order::Little,std::uint32_t(0xFFFFFFFF)));
    assert((!build_motion_copy<Motion,Bone,Vec,Angles>(payload,84)));
    assert(a.integer(8,Order::Little,std::uint32_t(0x01)));
    // Canali inattivi non sono letti (anche gli offset sentinella).
    m=build_motion_copy<Motion,Bone,Vec,Angles>(payload,84);
    assert(m && m->keys[0].arrays.translation && !m->keys[0].arrays.rotation && !m->keys[0].arrays.scale);
    ::operator delete(m);
    assert(a.integer(2,Order::Little,std::uint16_t(0xFFFF)));
    assert((!build_motion_copy<Motion,Bone,Vec,Angles>(payload,84)));
    std::puts("PASS: file section chain, bounded owned motion vectors/angles/scale, malformed inputs");
    return 0;
}
#ifndef JET2_INTEGRATED_SECTION_TEST
int main() { return run_section_motion_test(); }
#endif
