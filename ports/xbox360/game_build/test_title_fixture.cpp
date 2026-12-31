// Fixture originale del titolo: verifica i decoder realmente usati da WideParseTitle.
#include "JSRF/Files/Xbox360Map.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
#include "JSRF/Files/Xbox360Demo.hpp"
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
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1];
    const std::string names[]={"Title","TitleE","TitleF","TitleG","TitleS"};
    for(auto& name:names){
        auto dat=read(root+"/Media/Title/"+name+".dat");
        auto bin=read(root+"/Media/Title/"+name+".bin");
        MapPlan p;assert(map_plan(dat.data(),dat.size(),false,p));
        assert(p.groups.size()==2&&p.groups[0].entries.size()==1&&p.groups[1].entries.size()==7);
        auto tex=p.groups[0].entries[0];PlayerTexturePlan t{};
        View header(tex.data,tex.size);uint32_t key=0;
        assert(header.le32(0,key)&&key==0xD1000009);
        assert(player_texture_plan(tex.data,tex.size,t)&&t.width==4&&t.pixelBytes==8);
        for(auto span:p.groups[1].entries){Raw m(copy_model_section(span.data,span.size));assert(m);}
        assert(!map_plan(dat.data(),dat.size()-1,false,p));
        assert(map_plan(bin.data(),bin.size(),true,p,false));
        assert(p.groups[0].entries.size()==7&&p.groups[1].entries.size()==1);
        for(auto span:p.groups[0].entries)assert(!span.data&&!span.size);
        auto span=p.groups[1].entries[0];
        auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(span.data,span.size);
        assert(m&&m->frames==2&&m->bones==1&&m->keys[0].arrays.translation[1].x==0.125f);
        ::operator delete(m);
        assert(!map_plan(bin.data(),bin.size()-1,true,p,false));
    }
    auto demo=read(root+"/Media/Title/playdemo00.dat");DemoPlan d{};
    assert(demo_plan(demo.data(),demo.size(),d)&&d.mission==0x5A&&d.chars[0]==1);
    assert(d.entries.size()==1&&d.entries[0].frames==60&&d.entries[0].players[0]==52);
    assert(d.entries[0].cameraCount==1&&d.entries[0].cameras==112&&d.players.size()==1&&d.players[0].size==60);
    assert(d.cameraArrays.size()==1&&d.cameraArrays[0].size==48&&d.keys.empty());
    uint16_t record[4]{};assert(demo_input_to_native(demo.data()+104,8,record));
    assert(record[0]==(0x8000|60)&&!record[1]&&!record[2]&&!record[3]);
    View v(demo.data(),demo.size());uint32_t mode=0;float eye=0;
    assert(v.le32(120,mode)&&mode==4&&v.f32(132,eye)&&eye==3.0f);
    assert(!demo_plan(demo.data(),demo.size()-1,d));
    demo[105]=0;assert(!demo_plan(demo.data(),demo.size(),d)); // run senza sentinel
    std::puts("JET2_TITLE_FIXTURE_HOST PASS: five language pairs, seven models, motion, BC1 and demo replay/camera");
}
