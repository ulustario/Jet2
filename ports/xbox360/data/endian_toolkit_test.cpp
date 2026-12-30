#include "disc_headers.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main() {
    std::array<std::uint8_t,40> bytes{};
    auto* p=bytes.data()+1; // intenzionalmente non allineato
    Writer w(p,39); View v(p,39);
    const std::uint64_t x=UINT64_C(0x0123456789ABCDEF);
    assert(w.integer(0,Order::Little,x) && w.integer(8,Order::Big,x));
    assert(p[0]==0xEF && p[7]==0x01 && p[8]==0x01 && p[15]==0xEF);
    std::uint64_t y=0; assert(v.le64(0,y) && y==x); assert(v.be64(8,y) && y==x);
    const auto min32=(std::numeric_limits<std::int32_t>::min)();
    assert(w.integer(16,Order::Big,min32) && p[16]==0x80);
    std::int32_t si=0; assert(v.integer(16,Order::Big,si) && si==min32);
    assert(w.integer(20,Order::Little,std::int16_t(-257)));
    std::int16_t s=0; assert(v.integer(20,Order::Little,s) && s==-257);
    assert(w.floating(22,Order::Big,-2.0f));
    float f=0; assert(v.floating(22,Order::Big,f) && f==-2.0f);
    assert(w.floating(26,Order::Little,1.25));
    double d=0; assert(v.floating(26,Order::Little,d) && d==1.25);
    std::uint32_t untouched=999; assert(!v.be32(37,untouched) && untouched==999);
    auto before=bytes; assert(!w.integer(38,Order::Little,x) && bytes==before);
    assert(!v.array(0,std::size_t(-1),8));
    std::puts("PASS: BE/LE 8/16/32/64, signed, floating, unaligned, bounds, round-trip");
}
