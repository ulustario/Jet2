#include "../../../src/JSRF/Files/Xbox360GrindPath.hpp"
#include <array>
#include <cassert>
#include <cstdio>
struct Vec { float x,y,z; };
struct Node { Vec pos,normal; };
struct Record { Node* nodes; std::uint32_t nodeCnt,flags; };
using jet2::xbox360::disc::build_grind_path;
static void put32(std::uint8_t* p, std::uint32_t x) {
    for (unsigned i=0;i<4;i++) p[i]=static_cast<std::uint8_t>(x>>(8*i));
}
int main() {
    // Due nodi e intestazione su buffer volutamente disallineato.
    std::array<std::uint8_t,61> bytes{};
    auto* b=bytes.data()+1;
    put32(b,12); put32(b+4,2); put32(b+8,0x12345678);
    const std::uint32_t values[] = {0x3f800000,0xc0000000,0x40400000,0,0x3f800000,0,
                                    0x40800000,0x40a00000,0xc0c00000,0,0,0x3f800000};
    for (unsigned i=0;i<12;i++) put32(b+12+i*4,values[i]);
    auto* r=build_grind_path<Record,Node>(b,60);
    assert(r && r->flags==0x12345678 && r->nodeCnt==2);
    assert(r->nodes==reinterpret_cast<Node*>(r+1));
    assert(r->nodes[0].pos.x==1 && r->nodes[0].pos.y==-2 && r->nodes[0].pos.z==3);
    assert(r->nodes[0].normal.y==1 && r->nodes[1].pos.x==4 && r->nodes[1].pos.y==5 && r->nodes[1].pos.z==-6 && r->nodes[1].normal.z==1);
    bytes.fill(0); assert(r->nodes[1].pos.z==-6); ::operator delete(r);
    put32(b,12); put32(b+4,2); put32(b+8,7);
    r=build_grind_path<Record,Node>(b,59); assert(r && !r->nodes && !r->nodeCnt && r->flags==7); ::operator delete(r);
    put32(b+4,0xffffffff); r=build_grind_path<Record,Node>(b,60); assert(r && !r->nodes && !r->nodeCnt); ::operator delete(r);
    put32(b,0xffffffff); put32(b+4,1); r=build_grind_path<Record,Node>(b,60); assert(r && !r->nodes && !r->nodeCnt); ::operator delete(r);
    assert((!build_grind_path<Record,Node>(b,11)));
    assert((!build_grind_path<Record,Node>(nullptr,60)));
    std::puts("PASS: grind path 2 nodes, signed floats, ownership, truncated, overflow, null");
}
