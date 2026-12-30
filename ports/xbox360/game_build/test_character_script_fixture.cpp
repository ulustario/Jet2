// Asset sintetici: verifica decoder realmente chiamati dal loader e dallo script.
#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360PlayerBin.hpp"
#include "JSRF/Files/Xbox360Model.hpp"
#include "JSRF/Files/Xbox360PlayerTexture.hpp"
#include "JSRF/Sound/WaveBank.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
namespace bank=jet2::xbox360::bank;
using Bytes=std::vector<uint8_t>;
struct RawDelete {void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const void* p,size_t at){T v{};std::memcpy(&v,static_cast<const uint8_t*>(p)+at,sizeof v);return v;}
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
struct Vec {float x,y,z;};
struct Angles {short x,y,z;};
struct Bone {uint32_t channels;struct {Vec* translation;Angles* rotation;Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones;short frames;Bone* keys;};
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1];
    auto file=[&](const char* path){return read(root+"/"+path);};
    auto bin=file("Media/Mission/mssn0304.bin");
    MissionBinPlan plan;assert(mission_bin_plan(bin.data(),bin.size(),plan));
    Bytes native(bin.size());assert(normalize_mission_bin(bin.data(),bin.size(),plan,native.data()));
    auto cmd=get<uint32_t>(native.data(),0x184);
    assert(get<uint32_t>(native.data(),0x188)==3);
    const uint32_t ops[]={45,87,59},args[]={0,1,0},flags[]={(1u<<19)+(0x1A5u<<3),(1u<<19)+(0x1A6u<<3),(1u<<19)+(0x1A7u<<3)};
    for(unsigned i=0;i<3;++i){
        auto at=cmd+i*0x54;
        assert(get<uint32_t>(native.data(),at+16)==ops[i]&&get<uint32_t>(native.data(),at+20)==args[i]);
        auto wr=get<uint32_t>(native.data(),at+8);assert(get<uint32_t>(native.data(),at+12)==1&&get<uint32_t>(native.data(),wr)==flags[i]);
        auto cond=get<uint32_t>(native.data(),at);
        assert(get<uint32_t>(native.data(),at+4)==(i?2u:1u));
        if(i)assert(get<uint32_t>(native.data(),cond)==flags[i-1]);
        assert(get<uint32_t>(native.data(),cond+(i?4:0))==(flags[i]&~(1u<<19)));
    }
    assert(!mission_bin_plan(bin.data(),bin.size()-1,plan));
    for(unsigned i=0;i<2;++i){
        auto b=file(i?"Media/Player/Beat.bin":"Media/Player/NSizeCom.bin");
        AnimationRecord st{},ta{},motions[329]{},cam[4]{};
        assert(player_parameter_records(b.data(),b.size(),st,ta)&&st.data);
        Raw stats(copy_player_stats(st.data,st.size));assert(stats&&get<int>(stats.get(),0)==(i?137:101));
        assert(get<float>(stats.get(),0x1E0+4)==-2.5f);
        assert(animation_sections(b.data(),b.size(),1,2,motions,cam)&&motions[i].data&&!motions[1-i].data);
        auto* motion=build_motion_copy<Motion,Bone,Vec,Angles>(motions[i].data,motions[i].size);
        assert(motion&&motion->frames==2&&motion->keys[0].arrays.translation[1].x==(i?0.375f:0.125f));::operator delete(motion);
        if(i)assert(!ta.data);else{Raw t(copy_player_tables(ta.data,ta.size));assert(t&&get<int>(t.get(),0)==7);}
        assert(!player_parameter_records(b.data(),b.size()-1,st,ta));
    }
    auto dat=file("Media/Player/Beat.dat");std::vector<PlayerDatRecord> rec;
    assert(player_dat_records(dat.data(),dat.size(),rec)&&rec.size()==3);
    assert(rec[0].kind==PlayerDatKind::PartKeys&&rec[1].kind==PlayerDatKind::Model&&rec[2].kind==PlayerDatKind::Texture);
    Raw keys(reinterpret_cast<uint8_t*>(copy_player_part_keys(rec[0].data,rec[0].size)));
    assert(keys&&get<uint32_t>(keys.get(),0)==1&&get<uint32_t>(keys.get(),4)==0xD1000014);
    Raw model(copy_model_section(rec[1].data,rec[1].size));assert(model);
    PlayerTexturePlan tex{};assert(player_texture_plan(rec[2].data,rec[2].size,tex)&&tex.width==4&&tex.pixelBytes==8);
    assert(!player_dat_records(dat.data(),dat.size()-1,rec));
    for(unsigned i=0;i<2;++i){auto b=file(i?"Media/Sounds/SE/pv_beat.dat":"Media/Sounds/SE/p_cmn.dat");
        bank::WaveEntry waves[44]{};uint32_t n=0;unsigned want=i?26:36;
        assert(bank::parse(b.data(),b.size(),waves,want,n)&&n==want);
        for(unsigned j=0;j<n;++j)assert(waves[j].tag==1&&waves[j].channels==1&&waves[j].rate==22050&&waves[j].bits==16);
        assert(!bank::parse(b.data(),b.size()-1,waves,want,n));
    }
    std::puts("JET2_CHARACTER_SCRIPT_FIXTURE_HOST PASS: mission command flags, shared/character motion+stats+tables, model/texture, two silent banks");
}
