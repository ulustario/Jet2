// Catena fittizia di descrittori e banco vuoto, nessun asset.
#include "../../../src/JSRF/Files/Xbox360EventDat.hpp"
#include <cassert>
#include <cstring>

namespace e=jet2::xbox360::eventdat;
namespace d=jet2::xbox360::disc;
static void w(uint8_t* b,size_t n,size_t at,uint32_t v) { assert(d::Writer(b,n).integer(at,d::Order::Little,v)); }
int main() {
    uint8_t bytes[1024]{},copy[1024]{};
    // Intervalli di 64 byte anche per i sub-record del dialogo.
    for(size_t i=0;i<11;++i) w(bytes,sizeof bytes,16+i*64+4,uint32_t(16+(i+1)*64));
    const size_t audio=16+11*64+16;
    w(bytes,sizeof bytes,audio+4,0); // nessun suono
    std::memcpy(copy,bytes,sizeof bytes);
    e::Parts parts{};
    assert(e::parse(bytes,sizeof bytes,parts));
    assert(parts.at[10]==16+10*64 && parts.audioAt==audio && !parts.audioCount);
    bool dialogue=true;
    assert(e::dialogue_present(bytes,parts,dialogue) && !dialogue);
    w(bytes,sizeof bytes,parts.at[2]+2*16+8,4);
    assert(e::dialogue_present(bytes,parts,dialogue) && dialogue);
    std::memcpy(bytes,copy,sizeof bytes);
    assert(std::memcmp(copy,bytes,sizeof bytes)==0);
    w(bytes,sizeof bytes,audio+4,1); assert(e::parse(bytes,sizeof bytes,parts) && parts.audioCount==1);
    assert(!e::parse(bytes,audio+16,parts));
    w(bytes,sizeof bytes,16+4,16); assert(!e::parse(bytes,sizeof bytes,parts)); // ciclo
    std::memcpy(bytes,copy,sizeof bytes);
    w(bytes,sizeof bytes,16+4,0xffffffff);assert(!e::parse(bytes,sizeof bytes,parts));
    return 0;
}
