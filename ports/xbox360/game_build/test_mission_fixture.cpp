// Verifica host delle fixture missione con decoder realmente usati da WideFiles.
#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360MissionDat.hpp"
#include "JSRF/Files/Xbox360StageBin.hpp"
#include "JSRF/Files/Xbox360StageExtras.hpp"
#include "JSRF/Files/Xbox360Mark.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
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
struct Bone {uint32_t channels; struct {Vec* translation; Angles* rotation; Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones; short frames; Bone* keys;};
static Bytes read(const std::string& path){
    std::ifstream f(path,std::ios::binary);assert(f);
    return Bytes(std::istreambuf_iterator<char>(f),{});
}
static uint32_t native(const uint8_t* p,size_t at){
    uint32_t x=0;std::memcpy(&x,p+at,sizeof x);return x;
}
static void put32(Bytes& data,size_t at,uint32_t value){
    assert(at+4<=data.size());
    for(unsigned i=0;i<4;++i)data[at+i]=uint8_t(value>>(i*8));
}
static void test_mission_exit_domain(){
    // Tabelle reali PPC32: Cmd=0x54, MissionExit=0x44. Gli argomenti
    // scalari (anche negativi) non sono offset e non vanno ribasati.
    constexpr size_t normal=0x220,exits=normal+0x54,end=exits+6*0x44;
    constexpr uint32_t legal[]={251,252,253,254,255,257};
    Bytes bin(end);put32(bin,0x18C,normal);put32(bin,0x190,1);
    put32(bin,normal+16,230);put32(bin,normal+20,3);
    put32(bin,0x194,exits);put32(bin,0x198,6);
    for(unsigned i=0;i<6;++i){
        const auto r=exits+i*0x44;put32(bin,r,legal[i]);
        for(unsigned j=0;j<16;++j)put32(bin,r+4+j*4,0x89ABCDE0u+i+j);
    }
    MissionBinPlan plan;assert(mission_bin_plan(bin.data(),bin.size(),plan));
    Bytes normalized(bin.size());assert(normalize_mission_bin(bin.data(),bin.size(),plan,normalized.data()));
    assert(native(normalized.data(),normal+16)==230&&native(normalized.data(),normal+20)==3);
    for(unsigned i=0;i<6;++i){
        const auto r=exits+i*0x44;assert(native(normalized.data(),r)==legal[i]);
        for(unsigned j=0;j<16;++j){const auto f=r+4+j*4;assert(native(normalized.data(),f)==0x89ABCDE0u+i+j&&plan.pointers.count(f)==0);}
    }
    assert(!mission_bin_plan(bin.data(),bin.size()-1,plan));
    for(auto invalid:{0u,247u,250u,256u,258u,0xFFFFFFFFu}){
        put32(bin,exits+3*0x44,invalid);assert(!mission_bin_plan(bin.data(),bin.size(),plan));
    }
    put32(bin,exits+3*0x44,254);
    for(auto invalid:{248u,251u,254u,257u,0xFFFFFFFFu}){
        put32(bin,normal+16,invalid);assert(!mission_bin_plan(bin.data(),bin.size(),plan));
    }
    // Mantiene il controllo originale sugli offset stringa dei Cmd normali.
    put32(bin,normal+16,0xBE);put32(bin,normal+20,0xFFFFFFFFu);
    assert(!mission_bin_plan(bin.data(),bin.size(),plan));
    put32(bin,normal+16,230);put32(bin,normal+20,3);
    assert(mission_bin_plan(bin.data(),bin.size(),plan));
    std::puts("JET2_MISSION_EXIT_DOMAIN_HOST PASS: six stock exit opcodes, scalar arguments, normal domain and truncation");
}
int main(int argc,char** argv){
    assert(argc==2);test_mission_exit_domain();std::string root=argv[1];
    auto file=[&](const char* path){return read(root+"/"+path);};
    auto bin=file("Media/Mission/mssn0304.bin");
    MissionBinPlan plan;assert(mission_bin_plan(bin.data(),bin.size(),plan));
    Bytes normalized(bin.size());assert(normalize_mission_bin(bin.data(),bin.size(),plan,normalized.data()));
    assert(native(normalized.data(),0)==1&&native(normalized.data(),0x38)==0&&native(normalized.data(),0x20)==0&&native(normalized.data(),0x21C)==1);
    assert(!mission_bin_plan(bin.data(),bin.size()-1,plan));
    bin[0x20]=13;assert(!mission_bin_plan(bin.data(),bin.size(),plan));bin[0x20]=0;
    auto dat=file("Media/Mission/mssn0304.dat");std::vector<MissionTagRecord> tags;
    assert(mission_dat_plan(dat.data(),dat.size(),1,tags)&&tags.size()==1&&tags[0].index==0);
    Raw mesh(copy_model_section(tags[0].mesh.data,tags[0].mesh.size));assert(mesh);
    assert(native(mesh.get(),16+0x80+8)==0x1206&&native(mesh.get(),16+0x80+12)==32);
    assert(native(mesh.get(),16+0x80+4)==3&&native(mesh.get(),16+0x80+20)==3&&native(mesh.get(),16+0x80+24)==0);
    assert(!mission_dat_plan(dat.data(),dat.size()-1,1,tags));
    for(auto path:{"save/cache/Media/Mark/DEFAULT/JSRF_TEXS0.JTX","save/cache/Media/Mark/DEFAULT/JSRF_TEXS1.JTX"}){
        auto b=file(path);assert(mark_fixed_texture_size(b.size())&&!mark_fixed_texture_size(b.size()-1));
        for(unsigned i=0;i<8;++i)assert(b[i]==255);
    }
    auto stage=file("Media/Stage/Stg01_.bin");Raw stageNative(copy_stage_bin(stage.data(),stage.size()));assert(stageNative);
    assert(native(stageNative.get(),24)==2&&native(stageNative.get(),28)==0&&native(stageNative.get(),32)==1&&native(stageNative.get(),36)==2);
    auto visual=native(stageNative.get(),16);assert(native(stageNative.get(),visual+8)==1&&native(stageNative.get(),visual+16)==2);
    assert(!copy_stage_bin(stage.data(),stage.size()-1));
    auto tb=file("Media/Stage/Stg01_t.bin");std::vector<StageExtraRecord> extras;
    assert(stage_extra_records(tb.data(),tb.size(),true,extras)&&extras.size()==1&&extras[0].group==0&&extras[0].index==0);
    auto mo=build_motion_copy<Motion,Bone,Vec,Angles>(extras[0].data,extras[0].size);
    assert(mo&&mo->bones==1&&mo->frames==2);::operator delete(mo);
    assert(!stage_extra_records(tb.data(),tb.size()-1,true,extras));
    auto td=file("Media/Stage/Stg01_t.dat");assert(stage_extra_records(td.data(),td.size(),false,extras)&&extras.size()==3);
    assert(extras[0].kind==StageExtraKind::PartKeys&&extras[1].kind==StageExtraKind::Model&&extras[2].kind==StageExtraKind::Texture);
    Raw backdrop(copy_model_section(extras[1].data,extras[1].size));assert(backdrop);
    PlayerTexturePlan tex{};assert(player_texture_plan(extras[2].data,extras[2].size,tex)&&tex.width==4&&tex.pixelBytes==8);
    assert(!stage_extra_records(td.data(),td.size()-1,false,extras));
    for(unsigned i=0;i<2;++i){
        auto set=file(i?"Media/Stage/Stg01_01.dat":"Media/Stage/Stg01_00.dat");StageSetPlan p{};
        assert(stage_modelset_plan(set.data(),set.size(),2,p)&&p.models.size()==1&&p.models[0].model==i);
        Raw m(copy_model_section(p.models[0].mesh,p.models[0].meshSize));assert(m);
        assert(native(m.get(),16+0x80+8)==0x112);
        assert(!stage_modelset_plan(set.data(),set.size()-1,2,p));
    }
    std::puts("JET2_SYNTHETIC_MISSION_FIXTURE_HOST PASS: mission BIN/DAT triangle, 2 mark BC2, stage BIN/t.bin/t.dat, 2 model sets, truncation");
}
