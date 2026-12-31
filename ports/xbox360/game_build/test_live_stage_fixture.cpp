// Volumi realmente decodificati dal parser Stage.bin; floor invariato.
#include "JSRF/Files/Xbox360StageBin.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete {void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const uint8_t* p,size_t at){T v{};std::memcpy(&v,p+at,sizeof v);return v;}
// IsInVolume usa il prodotto scalare contro sei normali uscenti.
static bool inside(const uint8_t* p,size_t volume,const float* xyz){
    for(unsigned i=0;i<6;++i){float side=0;for(unsigned a=0;a<3;++a){
        const auto at=(i*3+a)*4;side+=(xyz[a]-get<float>(p,volume+at))*get<float>(p,volume+72+at);}
        if(side>0)return false;
    }return true;
}
int main(int argc,char** argv){
    assert(argc==3);auto read=[](const char* path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});};
    const auto old=read(argv[1]),bytes=read(argv[2]);assert(old.size()==bytes.size());
    Raw native(copy_stage_bin(bytes.data(),bytes.size())),prior(copy_stage_bin(old.data(),old.size()));assert(native&&prior);
    const auto* p=native.get();const auto* q=prior.get();
    auto visual=get<uint32_t>(p,16),region=visual+get<uint32_t>(p,visual+4),sub=visual+get<uint32_t>(p,region+0x90),visible=visual+get<uint32_t>(p,region+0x98);
    assert(get<uint32_t>(p,visual+8)==1&&get<uint32_t>(p,region+0x94)==1&&get<uint32_t>(p,region+0x9C)==1&&get<uint32_t>(p,visible)==0);
    for(unsigned i=0;i<6;++i)for(unsigned a=0;a<3;++a){
        const float normal=(a==i/2)?(i%2?-1.f:1.f):0.f;const auto at=(i*3+a)*4;
        assert(get<float>(p,region+at)==normal*64&&get<float>(p,sub+at)==normal*64);
        assert(get<float>(p,region+72+at)==normal&&get<float>(p,sub+72+at)==normal);
    }
    for(size_t i=0;i<bytes.size();++i)if(bytes[i]!=old[i])assert((i>=region&&i<region+72)||(i>=sub&&i<sub+72));
    // Eye/target iniziali stock, e player sul floor artificiale.
    const float points[][3]={{0,18,-38},{0,14,0},{0,0,0}};
    for(auto& xyz:points)assert(inside(p,region,xyz)&&inside(p,sub,xyz));
    assert(!inside(q,region,points[0])&&!inside(q,sub,points[0]));
    const float outside[3]={65,0,0};assert(!inside(p,region,outside)&&!inside(p,sub,outside));
    assert(!copy_stage_bin(bytes.data(),bytes.size()-1));
    std::puts("JET2_LIVE_STAGE_FIXTURE_HOST PASS: native Stage.bin region/subregion, real camera eye in volume, only visual points changed");
}
