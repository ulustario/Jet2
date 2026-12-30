#include "../../../src/JSRF/Files/Xbox360TalkEvent.hpp"
#include <cassert>
#include <cstdio>
using namespace jet2::xbox360;
static void word(std::vector<uint8_t>& v,uint32_t x){for(unsigned i=0;i<4;i++){v.push_back(x&255);x>>=8;}}
static std::vector<uint8_t> fixture(unsigned n){
    std::vector<uint8_t> v;
    for(unsigned i=0;i<4;i++)word(v,0x10000000+i);
    for(unsigned i=0;i<n;i++)word(v,i==0?0:1);
    for(unsigned t=0;t<5;t++)for(unsigned i=1;i<n;i++)word(v,t==0?1:0x100*t+i);
    for(unsigned i=1;i<n;i++)word(v,100+i);
    for(unsigned i=1;i<n;i++){v.push_back('A'+i);v.push_back('$');v.push_back('r');}
    return v;
}
int main(){
    std::vector<uint8_t> native;
    unsigned lang=42;auto five=fixture(5),six=fixture(6);
    assert(talk::dialogue(five.data(),five.size(),5,0,native,lang)&&lang==1);
    assert(talk::dialogue(six.data(),six.size(),6,5,native,lang)&&lang==4);
    // Numero e ordine delle tabelle native; lingua italiana in slot 4.
    uint32_t x=0;std::memcpy(&x,native.data()+8*4,4);assert(x==1);
    assert(native[native.size()-4]=='F'&&native.back()==0);
    assert(talk::dialogue(six.data(),six.size(),6,4,native,lang)&&lang==4);
    assert(native[native.size()-4]=='E'&&native.back()==0);
    auto old=native;six.pop_back();
    assert(!talk::dialogue(six.data(),six.size(),6,5,native,lang)&&native==old);
    assert(!talk::dialogue(five.data(),five.size(),5,6,native,lang));
    five[20]=0xff;five[21]=0xff;
    assert(!talk::dialogue(five.data(),five.size(),5,1,native,lang));
    std::vector<uint8_t> cam(16+4*160);
    disc::Writer writer(cam.data(),cam.size());
    auto put=[&](size_t at,uint32_t x){assert(writer.integer(at,disc::Order::Little,x));};
    for(size_t i=0;i<4;i++){
        size_t outer=16+i*160,base=outer+16,animEntry=outer+32,inputEntry=outer+72;
        put(outer,base);put(outer+8,144);
        put(animEntry+4,inputEntry-base);put(animEntry+8,24);
        put(inputEntry+4,outer+160-base);put(inputEntry+8,72);
        for(size_t j=0;j<16;j++)put(inputEntry+24+j*4,0x10203040+j);
    }
    std::array<talk::CameraRecord,4> records{};
    assert(talk::camera_records(cam.data(),cam.size(),records));
    uint32_t block[16]{};
    assert(talk::camera_input(cam.data(),cam.size(),records[3].input,block,sizeof(block)));
    assert(block[0]==0x10203040&&block[15]==0x1020304f);
    assert(!talk::camera_records(cam.data(),cam.size()-1,records));
    put(16+32+4,0);
    assert(!talk::camera_records(cam.data(),cam.size(),records));
    std::puts("XENON_TALK_DIALOGUE PASS: 5/6 languages, Italian slot, fallback, bounded camera records");
}
