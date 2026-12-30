#include "xenos_decode_cache.hpp"
#include <cassert>
#include <array>
using namespace jet2::xbox360::graphics;
struct Meta {unsigned n=0;};
int main(){
    DecodeCache<std::uint32_t,Meta,1,2> cache(320,192);
    std::array<std::uint8_t,64> src{},copy{};
    std::vector<std::uint32_t> out{1,2,3},result;Meta m{9},found{};
    auto key=[&](const auto& a){DecodeKey k{};k.words[0]=1;k.words[1]=4;k.spans[0]={a.data(),a.size()};return k;};
    DecodeSnapshot snapshot;
    assert(!cache.find(key(src),result,found));
    assert(cache.capture(key(src),out.size()*sizeof(uint32_t),snapshot));
    // Mutazione dopo snapshot: il tag deve riferirsi ai byte realmente
    // decodificati, non al buffer guest ormai differente.
    src[1]=9;
    assert(cache.retain(key(src),std::move(snapshot),out,m));
    assert(key(src).tag()==key(copy).tag());
    assert(!cache.find(key(src),result,found));
    assert(cache.find(key(copy),result,found)&&result==out&&found.n==9);
    auto different=key(copy);different.words[2]=16;assert(!cache.find(different,result,found));
    assert(cache.capture(key(src),sizeof(uint32_t)*out.size(),snapshot));
    out[0]=9;assert(cache.retain(key(src),std::move(snapshot),out,m));
    assert(cache.find(key(src),result,found)&&result[0]==9);
    src[2]=17;assert(cache.capture(key(src),out.size()*sizeof(uint32_t),snapshot));
    assert(cache.retain(key(src),std::move(snapshot),out,m));
    assert(cache.evictions==1&&cache.count==2&&cache.bytes<=320);
    DecodeKey invalid=key(src);invalid.spans[0].bytes=nullptr;
    assert(!cache.capture(invalid,0,snapshot)&&!cache.find(invalid,result,found));
    assert(!cache.capture(key(src),192,snapshot));
    cache.clear();assert(cache.bytes==0&&cache.count==0);
}
