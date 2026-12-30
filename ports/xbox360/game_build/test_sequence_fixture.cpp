// Test host deserializza le fixture del gate con i medesimi decoder del target.
#include "JSRF/Files/Xbox360BootResources.hpp"
#include "JSRF/Files/Xbox360Model.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
#include "JSRF/Sound/WaveBank.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
struct Vec {float x,y,z;};
struct Angles {short x,y,z;};
struct Bone {uint32_t channels; struct {Vec* translation; Angles* rotation; Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones; short frames; Bone* keys;};
static std::vector<uint8_t> read(const std::string& path){
    std::ifstream f(path,std::ios::binary);
    assert(f);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char** argv){
    assert(argc==2);
    std::string root=argv[1];
    auto p=read(root+"/Media/Progress/Progress.dat");
    ProgressPlan plan{};
    assert(progress_plan(p.data(),p.size(),plan));
    assert(plan.models[0].data&&plan.models[1].data&&!plan.models[2].data);
    for(unsigned i=0;i<2;++i){
        auto* m=copy_model_section(plan.models[i].data,plan.models[i].size);
        assert(m); uint32_t nodes{};
        std::memcpy(&nodes,m+4,4);assert(nodes==1);
        ::operator delete(m);
    }
    auto* mo=build_motion_copy<Motion,Bone,Vec,Angles>(plan.motion.data,plan.motion.size);
    assert(mo&&mo->bones==1&&mo->frames==2&&mo->keys[0].arrays.translation[1].x==0.125f);
    ::operator delete(mo);
    assert(!progress_plan(p.data(),p.size()-1,plan));
    auto f=read(root+"/Media/Font/jetfont.dat");
    MapSpan spans[6]{};
    assert(boot_texture_plan(f.data(),f.size(),false,spans));
    for(unsigned i=0;i<6;++i){
        PlayerTexturePlan t{};
        assert(player_texture_plan(spans[i].data,spans[i].size,t)&&t.width==4&&t.pixelBytes==8&&t.key==0xD1000001u+i);
    }
    assert(!boot_texture_plan(f.data(),f.size()-1,false,spans));
    for(char language:std::string("JEFGSI")){
        auto startup=read(root+"/Media/Title/Logo"+language+".dat");
        MapSpan slots[2]{};
        assert(boot_texture_plan(startup.data(),startup.size(),true,slots));
        for(unsigned i=0;i<2;++i){
            PlayerTexturePlan t{};
            assert(player_texture_plan(slots[i].data,slots[i].size,t));
            assert(t.width==4&&t.pixelBytes==8&&t.key==0xD1000007+i);
        }
        assert(!boot_texture_plan(startup.data(),startup.size()-1,true,slots));
        assert(!boot_texture_plan(f.data(),f.size(),true,slots));
    }
    auto b=read(root+"/Media/Sounds/SE/se_sys.dat");
    jet2::xbox360::bank::WaveEntry e[16]{};
    uint32_t count=0;
    assert(jet2::xbox360::bank::parse(b.data(),b.size(),e,16,count)&&count==16);
    for(auto& x:e)assert(x.tag==1&&x.channels==1&&x.bits==16&&x.rate==22050&&x.bytes==300);
    assert(!jet2::xbox360::bank::parse(b.data(),b.size()-1,e,16,count));
    assert(!jet2::xbox360::bank::parse(b.data(),b.size(),e,15,count));
    std::puts("JET2_SYNTHETIC_SEQUENCE_FIXTURE_HOST PASS: actual progress/model/motion/font/bank decoders and truncation");
}
