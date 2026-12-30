#include "xenos_geometry_cache.hpp"
#include <cassert>
#include <array>
using namespace jet2::xbox360::graphics;
int main() {
    GeometryCache<unsigned,1,2> cache(320,256);
    std::array<uint8_t,64> v{},copy{};std::array<uint8_t,32> i{};
    auto key=[&](const auto& vertices){return GeometryIdentity{vertices.data(),vertices.size(),i.data(),i.size(),16};};
    unsigned a=1,b=2,c=3,released=0;
    auto release=[&](unsigned*){++released;};
    assert(!cache.find(key(v)));
    assert(cache.retain(key(v),&a,32,release));
    assert(cache.find(key(copy))==&a);
    copy[1]=7;
    // byte 1 non campionato: stesso tag, confronto completo diverso.
    assert(key(copy).tag()==key(v).tag());
    assert(!cache.find(key(copy)));
    assert(cache.retain(key(copy),&b,32,release));
    copy[2]=9;
    assert(!cache.find(key(copy)));
    assert(cache.retain(key(copy),&c,32,release));
    assert(released==1&&cache.count==2&&cache.bytes<=320);
    assert(cache.find(key(v))==nullptr);
    cache.clear(release);assert(released==3&&cache.count==0&&cache.bytes==0);
    assert(!cache.retain(key(v),&a,250,release));
}
