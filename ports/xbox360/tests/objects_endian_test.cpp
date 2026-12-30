#include "../../../src/JSRF/Files/Xbox360Objects.hpp"
#include "../../../src/JSRF/Files/Xbox360CollisionTree.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    std::array<std::uint8_t,161> a{};auto raw=a.data()+1;Writer w(raw,160);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,4);
    for(unsigned i=0;i<4;i++){u(16+i*16,80+i*16);u(20+i*16,i==3?0:32+i*16);u(24+i*16,16);}
    MapPlan p;assert(object_dat_plan(raw,144,true,p)&&p.groups.size()==4&&p.groups[3].kind==MapKind::Model);
    assert(!object_dat_plan(raw,143,true,p)&&!object_dat_plan(raw,144,false,p));
    std::array<std::uint8_t,161> c{};auto tree=c.data()+1;Writer cw(tree,160);
    auto t=[&](unsigned at,std::uint32_t x){assert(cw.integer(at,Order::Little,x));};
    t(0x24,0x30);t(0x30,0x40);t(0x34,3);t(0x38,0x64);t(0x3C,1);
    t(0x64,0x00000001);t(0x68,0x00020011);t(0x6C,0xABCD1234);
    assert(cw.floating(0,Order::Little,-1.25f));auto before=c;
    CollisionTreePlan cp;assert(collision_tree_plan(tree,160,cp)&&cp.spans.size()==4&&cp.pointers.size()==3);
    std::array<std::uint8_t,160> dest{};assert(normalize_collision_tree(tree,160,cp,dest.data())&&c==before);
    float f=0;std::memcpy(&f,dest.data(),4);assert(f==-1.25f);
    std::uint32_t x=0;std::memcpy(&x,dest.data()+0x68,4);assert(x==0x00020011);
    t(0x68,0x00030011);assert(!collision_tree_plan(tree,160,cp));c=before;
    t(0x28,0x30);assert(!collision_tree_plan(tree,160,cp));c=before;
    assert(!collision_tree_plan(tree,0x6F,cp));
    std::puts("Xbox360 stage/car DAT groups and collision tree bounds PASS");
    return 0;
}
