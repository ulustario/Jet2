#include "JSRF/Files/Xbox360StageBin.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include <algorithm>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete {void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const uint8_t* p,size_t at){T v{};std::memcpy(&v,p+at,sizeof v);return v;}
int main(int argc,char** argv){
    assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);
    Bytes bytes(std::istreambuf_iterator<char>(f),{});
    Raw native(copy_stage_bin(bytes.data(),bytes.size()));assert(native);
    auto* p=native.get();
    auto c=get<uint32_t>(p,0),g=c+get<uint32_t>(p,c),m=c+get<uint32_t>(p,g+24);
    auto v=c+get<uint32_t>(p,m+0x58),t=c+get<uint32_t>(p,m+0x60);
    assert(get<uint32_t>(p,c+4)==1&&get<uint32_t>(p,g+28)==1&&get<uint32_t>(p,m+0x5C)==4&&get<uint32_t>(p,m+0x64)==2);
    assert(t==v+4*16);
    for(unsigned i=0;i<4;++i)assert(get<float>(p,v+16*i+12)==1.0f);
    for(unsigned i=0;i<2;++i){
        auto at=t+i*8,index=get<uint32_t>(p,at),flags=get<uint32_t>(p,at+4);
        assert((flags&0xffff)==0x41);
        float vertices[3][3]{};
        for(unsigned j=0;j<3;++j)for(unsigned a=0;a<3;++a)
            vertices[j][a]=get<float>(p,v+((index>>(10*j))&0x3ff)*16+a*4);
        for(unsigned axis=0;axis<3;++axis){
            auto lo=(flags>>(16+axis*4))&3,hi=(flags>>(18+axis*4))&3;
            assert(lo<3&&hi<3);
            float min=std::min({vertices[0][axis],vertices[1][axis],vertices[2][axis]});
            float max=std::max({vertices[0][axis],vertices[1][axis],vertices[2][axis]});
            assert(min==vertices[lo][axis]&&max==vertices[hi][axis]);
        }
        // Segments A->B x B->C are both upward, nondegenerate.
        float ny=(vertices[1][2]-vertices[0][2])*(vertices[2][0]-vertices[1][0])-
                 (vertices[2][2]-vertices[1][2])*(vertices[1][0]-vertices[0][0]);
        assert(ny==256.0f);
    }
    auto original=bytes;
    bytes[t]=4;assert(!copy_stage_bin(bytes.data(),bytes.size()));bytes=original;
    bytes[t+6]|=3;assert(!copy_stage_bin(bytes.data(),bytes.size()));bytes=original;
    assert(!copy_stage_bin(bytes.data(),bytes.size()-1));
    std::puts("JET2_STAGE_FLOOR_FIXTURE_HOST PASS: native Stage.bin floor, indices, six AABB selectors, winding and malformed data");
}
