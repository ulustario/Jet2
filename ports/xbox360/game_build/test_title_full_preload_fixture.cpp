// Host dei parser finali preload, verifica stage ID/asset e cache non pre-seeded.
#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360StageBin.hpp"
#include "JSRF/Files/Xbox360StageExtras.hpp"
#include "JSRF/Files/Xbox360Mark.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
#include "JSRF/Files/Xbox360Model.hpp"
#include "JSRF/Files/Xbox360PlayerTexture.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete {void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
struct Vec {float x,y,z;};
struct Angles {short x,y,z;};
struct Bone {uint32_t channels;struct {Vec* translation;Angles* rotation;Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones;short frames;Bone* keys;};
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
static uint32_t native(const uint8_t* p,size_t at){uint32_t x=0;std::memcpy(&x,p+at,sizeof x);return x;}
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1];
    auto file=[&](const std::string& path){return read(root+"/"+path);};
    auto mb=file("Media/Mission/mssn0090.bin");MissionBinPlan plan;
    assert(mission_bin_plan(mb.data(),mb.size(),plan));Bytes dest(mb.size());
    assert(normalize_mission_bin(mb.data(),mb.size(),plan,dest.data())&&native(dest.data(),0)==0x10000&&native(dest.data(),0x21C)==1);
    auto stage=file("Media/Stage/Stg10_.bin");Raw sn(copy_stage_bin(stage.data(),stage.size()));assert(sn);
    assert(native(sn.get(),24)==2&&native(sn.get(),28)==0&&native(sn.get(),32)==1&&native(sn.get(),36)==2);
    assert(!copy_stage_bin(stage.data(),stage.size()-1));
    auto tb=file("Media/Stage/Stg10_t.bin");std::vector<StageExtraRecord> extras;
    assert(stage_extra_records(tb.data(),tb.size(),true,extras)&&extras.size()==1);
    auto* mo=build_motion_copy<Motion,Bone,Vec,Angles>(extras[0].data,extras[0].size);
    assert(mo&&mo->bones==1&&mo->frames==2);::operator delete(mo);
    auto td=file("Media/Stage/Stg10_t.dat");
    assert(stage_extra_records(td.data(),td.size(),false,extras)&&extras.size()==3);
    Raw backdrop(copy_model_section(extras[1].data,extras[1].size));assert(backdrop);
    PlayerTexturePlan t{};assert(player_texture_plan(extras[2].data,extras[2].size,t)&&t.width==4&&t.pixelBytes==8);
    for(unsigned i=0;i<2;++i){
        auto set=file(i?"Media/Stage/Stg10_01.dat":"Media/Stage/Stg10_00.dat");StageSetPlan p{};
        assert(stage_modelset_plan(set.data(),set.size(),2,p)&&p.models.size()==1&&p.models[0].model==i);
        Raw mesh(copy_model_section(p.models[0].mesh,p.models[0].meshSize));assert(mesh);
        assert(!stage_modelset_plan(set.data(),set.size()-1,2,p));
        auto mark=file(i?"Media/Mark/PRESS/JSRF_TEXSx0.JTX":"Media/Mark/PRESS/JSRF_TEXS_0.JTX");
        assert(mark_fixed_texture_size(mark.size())&&!mark_fixed_texture_size(mark.size()-1));
        uint16_t color=0;View v(mark.data(),mark.size());
        for(size_t at=0;at<mark.size();at+=16){
            for(unsigned j=0;j<8;++j)assert(mark[at+j]==255);
            assert(v.integer(at+8,Order::Little,color)&&color==(i?0x07E0:0xF800));
        }
        // Nessun output precostruito che possa nascondere errore WriteTagTexture.
        std::ifstream cache(root+"/save/cache/Media/Mark/DEFAULT/JSRF_TEXS"+std::to_string(i)+".JTX",std::ios::binary);
        assert(!cache);
    }
    std::puts("JET2_TITLE_FULL_PRELOAD_FIXTURE_HOST PASS: mission stage0x10000, Stg10 model sets and PRESS BC2, cache initially empty");
}
