// Fixture di soli numeri e stringhe fittizie (nessun contenuto musicale).
#include "../../../src/JSRF/Files/Xbox360EventScene.hpp"
#include <cassert>
#include <cstring>

namespace e=jet2::xbox360::eventdat;
namespace d=jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
static size_t word(Bytes& b,uint32_t v) {
    const auto at=b.size();b.resize(at+4);
    assert(d::Writer(b.data(),b.size()).integer(at,d::Order::Little,v));
    return at;
}
static uint32_t native(const Bytes& b,size_t at) {
    uint32_t v{};std::memcpy(&v,b.data()+at,4);return v;
}
int main() {
    Bytes scene(48,0x55),out;
    word(scene,1000);word(scene,1);word(scene,0);word(scene,0);word(scene,1); // un attore
    for(int i=0;i<5;++i) word(scene,0);
    for(int i=0;i<8;++i) word(scene,0); // tabelle fino a fov
    word(scene,1); // cue audio
    const auto cueStart=word(scene,123);
    word(scene,150);const auto cueID=word(scene,7);word(scene,65);word(scene,0);
    word(scene,0x3f800000);word(scene,0);word(scene,0);word(scene,0xffffffff);word(scene,2);
    word(scene,0);word(scene,0); // look, effects
    word(scene,1);const auto voiceStart=word(scene,321);
    word(scene,400);word(scene,9);word(scene,0);word(scene,0);
    word(scene,0);word(scene,1);const auto soundFrame=word(scene,555);word(scene,8); // fades, soundList
    word(scene,0);word(scene,0); // paths, spanValues
    word(scene,1);word(scene,0); // motion file, extra
    word(scene,1);word(scene,2);word(scene,3);
    const auto opaque=scene.size();scene.resize(scene.size()+24,0xab);
    const auto name=scene.size();scene.insert(scene.end(),{'t','e','s','t',0});
    while(scene.size()%4) scene.push_back(0);
    word(scene,0);word(scene,1);scene.insert(scene.end(),{'a',0}); // no models, one animation name
    auto original=scene;
    assert(e::scene_native(scene.data(),scene.size(),out));
    assert(scene==original);
    assert(native(out,cueStart)==123 && native(out,cueID)==7);
    assert(native(out,voiceStart)==321 && native(out,soundFrame)==555);
    assert(out[opaque]==0xab && out[name]=='t');
    assert(!e::scene_native(scene.data(),scene.size()-1,out));
    // Dialogue: una linea, due pagine; marcatori adiacenti e ultimo al limite.
    Bytes text;
    for(int i=0;i<4;++i) word(text,0);
    word(text,1);for(int i=1;i<5;++i) word(text,0);
    const auto pages=word(text,2);
    for(int i=0;i<4;++i) word(text,i);
    const auto page1=word(text,1234);word(text,5678);
    const auto dataAt=text.size();text.insert(text.end(),{'$','r','$','r'});
    assert(e::dialogue_native(text.data(),text.size(),out));
    assert(native(out,pages)==2 && native(out,page1)==1234);
    assert(out[dataAt]=='$' && out.back()==0 && out.size()==text.size()+1);
    assert(!e::dialogue_native(text.data(),text.size()-1,out));
    return 0;
}
