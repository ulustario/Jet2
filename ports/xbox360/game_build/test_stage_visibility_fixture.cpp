// Verifica il file sintetico col decoder reale, inclusi campi floating e offset.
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
template<class T> T get(const uint8_t* p,size_t at){T v{};std::memcpy(&v,p+at,sizeof v);return v;}
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream file(argv[1],std::ios::binary);assert(file);
    Bytes bytes(std::istreambuf_iterator<char>(file),{});
    Raw native(copy_stage_bin(bytes.data(),bytes.size()));assert(native);
    auto* p=native.get();
    auto visual=get<uint32_t>(p,16);
    auto region=visual+get<uint32_t>(p,visual+4);
    auto sub=visual+get<uint32_t>(p,region+0x90);
    auto visible=visual+get<uint32_t>(p,region+0x98);
    assert(get<uint32_t>(p,visual+8)==1 && get<uint32_t>(p,region+0x94)==1);
    assert(get<uint32_t>(p,region+0x9C)==1 && get<uint32_t>(p,visible)==0);
    for(unsigned i=0;i<6;++i)for(unsigned j=0;j<3;++j) {
        float normal=j==i/2 ? (i%2 ? -1.f : 1.f) : 0.f;
        size_t at=(i*3+j)*4;
        assert(get<float>(p,region+at)==normal*10.f);
        assert(get<float>(p,sub+at)==normal*5.f);
        assert(get<float>(p,region+72+at)==normal);
        assert(get<float>(p,sub+72+at)==normal);
    }
    assert(!copy_stage_bin(bytes.data(),bytes.size()-1));
    bytes[visible]=1;assert(!copy_stage_bin(bytes.data(),bytes.size()));bytes[visible]=0;
    bytes[region+0x94]=2;assert(!copy_stage_bin(bytes.data(),bytes.size()));bytes[region+0x94]=1;
    bytes[region+0x90]=1;assert(!copy_stage_bin(bytes.data(),bytes.size()));
    std::puts("JET2_STAGE_VISIBILITY_FIXTURE_HOST PASS: native Stage.bin, six plane points/normals, subregion and visible IDs, malformed data");
}
