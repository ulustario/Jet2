#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360PlayerBin.hpp"
#include "JSRF/Files/Xbox360Model.hpp"
#include "JSRF/Files/Xbox360PlayerTexture.hpp"
#include "JSRF/Files/Xbox360StageBin.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete{void operator()(void* p)const{::operator delete(p);}};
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
    auto cmd=get<uint32_t>(native.data(),0x184);assert(get<uint32_t>(native.data(),0x188)==8);
    auto coord=get<uint32_t>(native.data(),0x3C);
    assert(get<uint32_t>(native.data(),0x40)==1&&get<uint32_t>(native.data(),coord)==0);
    assert(get<float>(native.data(),coord+8)==1&&get<float>(native.data(),coord+12)==0&&get<float>(native.data(),coord+16)==-1);
    const uint32_t ops[]={45,52,73,87,77,87,59,66};
    for(unsigned i=0;i<8;++i)assert(get<uint32_t>(native.data(),cmd+0x54*i+16)==ops[i]);
    assert(get<uint32_t>(native.data(),cmd+0x54*2+20)==4&&get<uint32_t>(native.data(),cmd+0x54*2+24)==0);
    auto stage=file("Media/Stage/Stg01_.bin");Raw sn(copy_stage_bin(stage.data(),stage.size()));assert(sn);
    auto d=file("Media/Player/NSizeCom.bin");AnimationRecord sr{},tr{},motions[329]{},ca[4]{};
    assert(player_parameter_records(d.data(),d.size(),sr,tr)&&sr.data&&tr.data);
    Raw stats(copy_player_stats(sr.data,sr.size));assert(stats&&get<uint32_t>(stats.get(),0xB44)==1);
    for(unsigned i=0;i<21;++i)assert(get<uint32_t>(stats.get(),0x1328+i*16+12)<18);
    assert(animation_sections(d.data(),d.size(),1,2,motions,ca));
    unsigned seen=0;
    for(unsigned i=0;i<329;++i)if(motions[i].data){
        assert(i==0x4C||i==0x55||i==0x56||i==0x105);++seen;
        auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(motions[i].data,motions[i].size);
        assert(m&&m->bones==18&&m->frames==2&&m->channels==0x15);
        for(unsigned b=0;b<18;++b){assert(m->keys[b].arrays.translation&&m->keys[b].arrays.rotation&&m->keys[b].arrays.scale);assert(m->keys[b].arrays.scale[1].y==1.0f);}
        assert(m->keys[1].arrays.rotation[1].y==static_cast<short>((i%7+1)*32));::operator delete(m);
    }
    assert(seen==4);
    auto ch=file("Media/Player/Beat.bin");assert(player_parameter_records(ch.data(),ch.size(),sr,tr)&&sr.data&&!tr.data);
    Raw cs(copy_player_stats(sr.data,sr.size));assert(cs&&get<uint32_t>(cs.get(),0)==137);
    auto dat=file("Media/Player/Beat.dat");std::vector<PlayerDatRecord> rec;assert(player_dat_records(dat.data(),dat.size(),rec));
    unsigned models=0,textures=0;
    for(auto& r:rec)if(r.kind==PlayerDatKind::Model){
        Raw model(copy_model_section(r.data,r.size));assert(model&&get<uint32_t>(model.get(),4)==19);
        auto* p=model.get()+16;
        assert(get<uint32_t>(p,0x64)==18*0x80);
        for(unsigned i=0;i<17;++i)assert(get<uint32_t>(p,i*0x80+0x60)==(i+1)*0x80);
        assert(get<uint32_t>(p,17*0x80+0x60)==0);
        auto mesh=get<uint32_t>(p,18*0x80);assert(get<uint32_t>(p,mesh+8)==0x1218&&get<uint32_t>(p,mesh+12)==48);
        auto verts=get<uint32_t>(p,mesh);
        for(unsigned i=0;i<3;++i)assert(get<uint32_t>(p,verts+48*i+16)==0x100);
        ++models;
    }else if(r.kind==PlayerDatKind::Texture){PlayerTexturePlan t{};assert(player_texture_plan(r.data,r.size,t)&&t.width==4);++textures;}
    assert(models==4&&textures==2);
    auto misc=file("Media/Misc/Misc.dat");SectionCursor top,inner;SectionEntry a{},b{};
    assert(top.open(misc.data(),misc.size())&&top.next(a)&&inner.open(a.payload,a.size));
    assert(inner.next(b)&&!b.payload&&inner.next(b)&&!b.payload&&inner.next(b)&&b.payload);
    PlayerTexturePlan t{};assert(player_texture_plan(b.payload,b.size,t)&&t.width==4);
    std::puts("JET2_PLAYER_SPAWN_FIXTURE_HOST PASS: script, floor, 18-bone T/R/S, weighted MDLB, stats/collider and ribbons");
}
