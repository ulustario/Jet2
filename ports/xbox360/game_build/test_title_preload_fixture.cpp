// Verifica host con parser effettivi WideFiles, senza dati del gioco.
#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360MissionDat.hpp"
#include "JSRF/Files/Xbox360MiscBin.hpp"
#include "JSRF/Files/Xbox360MiscDat.hpp"
#include "JSRF/Files/Xbox360Objects.hpp"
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
struct Bone {uint32_t channels;struct {Vec* translation;Angles* rotation;Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones;short frames;Bone* keys;};
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
static uint32_t native(const uint8_t* p,size_t off){uint32_t x=0;std::memcpy(&x,p+off,sizeof x);return x;}
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1];
    auto file=[&](const char* path){return read(root+"/"+path);};
    auto bin=file("Media/Mission/mssn0090.bin");MissionBinPlan mission;
    assert(mission_bin_plan(bin.data(),bin.size(),mission));
    Bytes bytes(bin.size());assert(normalize_mission_bin(bin.data(),bin.size(),mission,bytes.data()));
    assert(native(bytes.data(),0)==1&&native(bytes.data(),0x21C)==1);
    assert(!mission_bin_plan(bin.data(),bin.size()-1,mission));
    auto dat=file("Media/Mission/mssn0090.dat");std::vector<MissionTagRecord> tags;
    assert(mission_dat_plan(dat.data(),dat.size(),1,tags)&&tags.size()==1&&tags[0].index==0);
    Raw mesh(copy_model_section(tags[0].mesh.data,tags[0].mesh.size));assert(mesh&&native(mesh.get(),16+0x80+8)==0x1206);
    assert(!mission_dat_plan(dat.data(),dat.size()-1,1,tags));
    auto mb=file("Media/Misc/Misc.bin");AnimationRecord mot[9]{},cam[5]{};
    assert(animation_sections(mb.data(),mb.size(),0,1,mot,cam));
    for(auto r:mot)assert(!r.data);
    for(auto r:cam)assert(!r.data);
    auto md=file("Media/Misc/Misc.dat");MiscDatPlan misc;
    assert(misc_dat_plan(md.data(),md.size(),misc)&&misc.groups[0].size()==3&&!misc.groups[0][0].data&&!misc.groups[0][1].data);
    auto mt=misc.groups[0][2];uint32_t key=0;assert(View(mt.data,mt.size).le32(0,key)&&key==0xD1000016);
    assert(!misc_dat_plan(md.data(),md.size()-1,misc));
    auto sb=file("Media/StgObj/StgObj11.bin");MapPlan p;
    assert(object_bin_plan(sb.data(),sb.size(),false,p)&&p.groups.size()==6);
    assert(p.groups[0].entries.size()==1&&p.groups[1].entries.size()==1);
    auto kr=p.groups[0].entries[0];assert(View(kr.data,kr.size).le32(4,key)&&key==0xD1000017);
    auto mr=p.groups[1].entries[0];auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(mr.data,mr.size);
    assert(m&&m->frames==2&&m->bones==1);::operator delete(m);
    for(unsigned i=2;i<6;++i)assert(p.groups[i].entries.empty());
    assert(!object_bin_plan(sb.data(),sb.size()-1,false,p));
    auto sd=file("Media/StgObj/StgObj11.dat");assert(object_dat_plan(sd.data(),sd.size(),false,p));
    assert(p.groups.size()==3&&p.groups[0].entries.size()==1&&p.groups[1].entries.empty()&&p.groups[2].entries.size()==1);
    auto t=p.groups[0].entries[0];PlayerTexturePlan tp{};
    assert(player_texture_plan(t.data,t.size,tp)&&tp.width==4&&tp.pixelBytes==8);
    assert(View(t.data,t.size).le32(0,key)&&key==0xD1000017);
    auto r=p.groups[2].entries[0];Raw model(copy_model_section(r.data,r.size));assert(model&&native(model.get(),16+0x80+4)==3);
    assert(!object_dat_plan(sd.data(),sd.size()-1,false,p));
    std::puts("JET2_TITLE_PRELOAD_FIXTURE_HOST PASS: mission0090, misc, StgObj11 model/motion/texture");
}
