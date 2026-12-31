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
#include "title_live_blink_source.inc"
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
    auto marker=file("synthetic_title_live_story.id");
    assert(std::string(marker.begin(),marker.end())=="JET2_TITLE_LIVE_STORY_FIXTURE_V1\n");
    assert(!std::ifstream(root+"/synthetic_character_script.id"));
    auto bin=file("Media/Mission/mssn0101.bin");
    MissionBinPlan plan;assert(mission_bin_plan(bin.data(),bin.size(),plan));
    Bytes native(bin.size());assert(normalize_mission_bin(bin.data(),bin.size(),plan,native.data()));
    auto cmd=get<uint32_t>(native.data(),0x184);assert(get<uint32_t>(native.data(),0x188)==8);
    auto coord=get<uint32_t>(native.data(),0x3C);
    assert(get<uint32_t>(native.data(),0x40)==1&&get<uint32_t>(native.data(),coord)==0);
    assert(get<float>(native.data(),coord+8)==1&&get<float>(native.data(),coord+12)==0&&get<float>(native.data(),coord+16)==-1);
    const uint32_t ops[]={44,52,72,87,77,87,58,66};
    const uint32_t firstArg[]={0,0,0,1,0,1,0,0};
    assert(get<uint32_t>(native.data(),0x14)==0x62A&&get<uint32_t>(native.data(),0)==0x10000);
    // Ogni comando consuma il flag precedente e imposta il proprio una sola volta.
    for(unsigned i=0;i<8;++i){
        auto at=cmd+0x54*i;
        const auto condition=get<uint32_t>(native.data(),at);
        const auto write=get<uint32_t>(native.data(),at+8);
        const uint32_t flag=(0x1B0+i)<<3;
        assert(get<uint32_t>(native.data(),at+4)==(i?2:1));
        assert(get<uint32_t>(native.data(),at+12)==1);
        if(i)assert(get<uint32_t>(native.data(),condition)==((flag-8)|(1<<19)));
        assert(get<uint32_t>(native.data(),condition+(i?4:0))==flag);
        assert(get<uint32_t>(native.data(),write)==(flag|(1<<19)));
        assert(get<uint32_t>(native.data(),at+16)==ops[i]);
        assert(get<uint32_t>(native.data(),at+20)==firstArg[i]);
        if(ops[i]==72)for(unsigned j=1;j<6;++j)assert(get<uint32_t>(native.data(),at+20+4*j)==0);
    }
    const auto block=get<uint32_t>(native.data(),0x18C),exit=get<uint32_t>(native.data(),0x194);
    assert(get<uint32_t>(native.data(),0x190)==1&&get<uint32_t>(native.data(),0x198)==1);
    assert(get<uint32_t>(native.data(),block+16)==230&&get<uint32_t>(native.data(),block+20)==0&&get<uint32_t>(native.data(),exit)==254);
    assert(get<uint32_t>(native.data(),block+4)==1&&get<uint32_t>(native.data(),get<uint32_t>(native.data(),block))==((0x1B7<<3)|(1<<19)));
    assert(!mission_bin_plan(bin.data(),bin.size()-1,plan));
    auto stage=file("Media/Stage/Stg10_.bin");Raw sn(copy_stage_bin(stage.data(),stage.size()));assert(sn);
    auto d=file("Media/Player/SSizeCom.bin");AnimationRecord sr{},tr{},motions[329]{},ca[4]{};
    assert(player_parameter_records(d.data(),d.size(),sr,tr)&&sr.data&&tr.data);
    Raw stats(copy_player_stats(sr.data,sr.size));assert(stats&&get<uint32_t>(stats.get(),0xB44)==1);
    for(unsigned i=0;i<21;++i)assert(get<uint32_t>(stats.get(),0x1328+i*16+12)<18);
    assert(animation_sections(d.data(),d.size(),1,2,motions,ca));
    unsigned seen=0;
    for(unsigned i=0;i<329;++i)if(motions[i].data){
        constexpr unsigned allowed[]={0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x41,0x42,0x43,0x44,0x4C,0x4D,0x4E,0x4F,0x50,0x55,0x56,0x5D,0x5E,0x105};
        bool known=false;for(unsigned id:allowed)known|=id==i;assert(known);++seen;
        auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(motions[i].data,motions[i].size);
        assert(m&&m->bones==18&&m->frames==2&&m->channels==0x15);
        for(unsigned b=0;b<18;++b){assert(m->keys[b].arrays.translation&&m->keys[b].arrays.rotation&&m->keys[b].arrays.scale);assert(m->keys[b].arrays.scale[1].y==1.0f);}
        assert(m->keys[1].arrays.rotation[1].y==static_cast<short>((i%7+1)*32));::operator delete(m);
    }
    assert(seen==20);
    auto ch=file("Media/Player/Yoyo.bin");assert(player_parameter_records(ch.data(),ch.size(),sr,tr)&&sr.data&&!tr.data);
    Raw cs(copy_player_stats(sr.data,sr.size));assert(cs&&get<uint32_t>(cs.get(),0)==137);
    auto dat=file("Media/Player/Yoyo.dat");std::vector<PlayerDatRecord> rec;assert(player_dat_records(dat.data(),dat.size(),rec));
    const unsigned slots[]={0,1,2,5,9};
    unsigned models=0,textures=0,keys=0;
    bool present[13]{};
    for(auto& r:rec)if(r.kind==PlayerDatKind::PartKeys){
        assert(r.section==0&&keys<5&&r.index==slots[keys]);
        Raw part(reinterpret_cast<uint8_t*>(copy_player_part_keys(r.data,r.size)));
        assert(part&&get<uint32_t>(part.get(),0)==1&&get<uint32_t>(part.get(),4)==0xD1000014);
        ++keys;
    }else if(r.kind==PlayerDatKind::Model){
        assert(r.section==1&&models<5&&r.index==slots[models]);
        Raw model(copy_model_section(r.data,r.size));assert(model&&get<uint32_t>(model.get(),4)==19);
        auto* p=model.get()+16;
        assert(get<uint32_t>(p,0x64)==18*0x80);
        for(unsigned i=0;i<17;++i)assert(get<uint32_t>(p,i*0x80+0x60)==(i+1)*0x80);
        assert(get<uint32_t>(p,17*0x80+0x60)==0);
        const auto mat=get<uint32_t>(p,18*0x80+4);
        assert(mat%4==0&&mat+20==r.size-16&&get<uint32_t>(p,18*0x80+0x6C)==1);
        assert(get<uint32_t>(p,mat)==0xFFFFFFFF&&get<uint32_t>(p,mat+4)==0x00FFFFFF&&get<uint32_t>(p,mat+8)==0x00FFFFFF&&get<uint32_t>(p,mat+12)==0&&get<float>(p,mat+16)==1.0f);
        auto mesh=get<uint32_t>(p,18*0x80);assert(get<uint32_t>(p,mesh+8)==0x1218&&get<uint32_t>(p,mesh+12)==48);
        auto verts=get<uint32_t>(p,mesh);
        for(unsigned i=0;i<3;++i)assert(get<uint32_t>(p,verts+48*i+16)==0x100);
        present[r.index]=true;++models;
    }else if(r.kind==PlayerDatKind::Texture){PlayerTexturePlan t{};assert(player_texture_plan(r.data,r.size,t)&&t.width==4);++textures;}
    assert(keys==5&&models==5&&textures==2);
    // Esegue il corpo Blink originale estratto dalla sorgente usata dal
    // target; l'oracolo indipendente prova due cicli e tutti i confini.
    unsigned blinkFrames=0;
    for(unsigned frame=0;frame<120;++frame){
        CPlayer p{};p.frameCounter=frame;p.partModels[0]=1;p.partModels[1]=5;p.partModels[2]=9;
        p.Blink();
        const auto phase=frame%60;
        const bool blinking=phase<=5||(phase>=21&&phase<=25);
        assert(p.partModels[0]==(blinking?2u:1u)&&p.partModels[1]==5&&p.partModels[2]==9);
        for(unsigned id:p.partModels)assert(id<13&&present[id]);
        blinkFrames+=blinking;
        // Gli altri indici non vengono sostituiti dal blink.
        for(unsigned index:{0u,2u,5u,9u}){
            p.partModels[0]=index;p.Blink();assert(p.partModels[0]==index);
        }
    }
    assert(blinkFrames==22);
    std::puts("JET2_LIVE_BLINK_HOST PASS: 120 original Blink frames including 22 selections of parsed model slot2");
    assert(!player_dat_records(dat.data(),dat.size()-1,rec));
    auto misc=file("Media/Misc/Misc.dat");SectionCursor top,inner;SectionEntry a{},b{};
    assert(top.open(misc.data(),misc.size())&&top.next(a)&&inner.open(a.payload,a.size));
    assert(inner.next(b)&&!b.payload&&inner.next(b)&&!b.payload&&inner.next(b)&&b.payload);
    PlayerTexturePlan t{};assert(player_texture_plan(b.payload,b.size,t)&&t.width==4);
    std::puts("JET2_TITLE_LIVE_STORY_FIXTURE_HOST PASS: script, floor, 18-bone T/R/S, weighted MDLB, stats/collider and ribbons");
}
