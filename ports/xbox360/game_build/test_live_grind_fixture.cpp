// Parser nativi e funzione stock LoadGrindPathStep, nessuna simulazione del giocatore.
#include "JSRF/Files/Xbox360StageBin.hpp"
#include "JSRF/Files/Xbox360PlayerBin.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include "live_grind_step_source.inc"
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete {void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const uint8_t* p,size_t at){T v{};std::memcpy(&v,p+at,sizeof v);return v;}
static Bytes read(const char* path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
struct Vec {float x,y,z;};
struct Angles {short x,y,z;};
struct Bone {uint32_t channels;struct {Vec* translation;Angles* rotation;Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones;short frames;Bone* keys;};
int main(int argc,char** argv){
    assert(argc==4||argc==5);const bool longRail=argc==5;const auto stage=read(argv[1]),old=read(argv[2]),shared=read(argv[3]);
    Raw s(copy_stage_bin(stage.data(),stage.size()));assert(s);const auto* p=s.get();
    const auto r=get<uint32_t>(p,8),len=get<uint32_t>(p,12),v=get<uint32_t>(p,16);
    assert(r+len==v&&v==get<uint32_t>(old.data(),16)+112);
    assert(std::equal(stage.begin(),stage.begin()+12,old.begin()));
    assert(std::equal(stage.begin()+20,stage.begin()+r,old.begin()+20));
    assert(std::equal(stage.begin()+v,stage.end(),old.begin()+get<uint32_t>(old.data(),16)));
    const auto lists=get<uint32_t>(p,r);assert(lists==4);
    const auto items=get<uint32_t>(p,r+lists);assert(get<uint32_t>(p,r+lists+4)==1);
    for(unsigned i=1;i<1024;++i)assert(get<uint32_t>(p,r+lists+8*i)==0&&get<uint32_t>(p,r+lists+8*i+4)==0);
    const auto path=get<uint32_t>(p,r+items),nodes=get<uint32_t>(p,r+path);
    assert(get<uint32_t>(p,r+path+4)==3&&get<uint32_t>(p,r+path+8)==0);
    const float box[]={1,.5,.5,1,.5,longRail?55.f:7.f};for(unsigned i=0;i<6;++i)assert(get<float>(p,r+path+12+i*4)==box[i]);
    const float zs[]={.5,longRail?24.f:4.f,longRail?55.f:7.f};for(unsigned i=0;i<3;++i){const auto at=r+nodes+i*24;assert(get<float>(p,at)==1&&get<float>(p,at+4)==.5&&get<float>(p,at+8)==zs[i]);assert(get<float>(p,at+12)==0&&get<float>(p,at+16)==1&&get<float>(p,at+20)==0);}
    auto bad=stage;bad[r+path]=0xff;bad[r+path+1]=0xff;assert(!copy_stage_bin(bad.data(),bad.size()));
    assert(!copy_stage_bin(stage.data(),stage.size()-1));
    AnimationRecord stats{},tr{},motions[329]{},ca[4]{};assert(player_parameter_records(shared.data(),shared.size(),stats,tr));
    Raw t(copy_player_tables(tr.data,tr.size));assert(t);assert(!copy_player_tables(tr.data,tr.size-1));
    GrindPathRow rows[32];std::memcpy(rows,t.get()+0x300,sizeof rows);CPlayer player;player.grindPathRows=rows;
    for(unsigned id:{0x48,0x4C})for(int back:{0,1}){player.currentAnimation=id;player.facingBackwards=back;player.LoadGrindPathStep();float expected=(id==0x48?.25f:.5f)+(back?.125f:0);assert(player.pathStep==expected&&player.pathLookahead==(back?1.f:.75f));}
    player.currentAnimation=0;player.LoadGrindPathStep();assert(player.pathStep==2&&player.pathLookahead==4);
    assert(animation_sections(shared.data(),shared.size(),1,2,motions,ca));
    const unsigned indices[]={0xd9,0xda,0xdb,0xdc,0xe0,0xe1,0xe2,0xe3};
    unsigned n=0;for(auto& x:motions)if(x.data)++n;assert(n==28);
    for(auto i:indices){assert(motions[i].data);auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(motions[i].data,motions[i].size);assert(m&&m->frames==2&&m->bones==18&&m->channels==0x15);::operator delete(m);}
    std::puts("JET2_LIVE_GRIND_FIXTURE_HOST PASS: native Stage rail, 3 nodes/positive cell0, stock state48/4C step, 8 synthetic motions");
}
