// Verifica i parser reali della nuova fixture visiva del titolo.
#include "JSRF/Files/Xbox360Map.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
#include "JSRF/Files/Xbox360Demo.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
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
template<class T>T get(const void* p,size_t at){T value{};std::memcpy(&value,static_cast<const uint8_t*>(p)+at,sizeof value);return value;}
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    assert(argc==2);const std::string root=argv[1];
    const auto marker=read(root+"/synthetic_title_visual.id");
    assert(std::string(marker.begin(),marker.end())=="JET2_TITLE_VISUAL_FIXTURE_V1\n");
    for(const char* name:{"Title","TitleE","TitleF","TitleG","TitleS"}){
        auto dat=read(root+"/Media/Title/"+name+".dat"),bin=read(root+"/Media/Title/"+name+".bin");
        MapPlan p;assert(map_plan(dat.data(),dat.size(),false,p));
        assert(p.groups.size()==2&&p.groups[0].entries.size()==1&&p.groups[1].entries.size()==7);
        auto tex=p.groups[0].entries[0];PlayerTexturePlan t{};View texView(tex.data,tex.size);
        uint32_t key=0,idx=1;uint16_t color=0;
        assert(texView.le32(0,key)&&key==0xD1000009&&player_texture_plan(tex.data,tex.size,t)&&t.width==4&&t.pixelBytes==8);
        assert(texView.le16(32,color)&&color==0xF81F&&texView.le32(36,idx)&&idx==0);
        for(unsigned i=0;i<7;++i){
            auto span=p.groups[1].entries[i];
            Raw m(copy_model_section(span.data,span.size));assert(m);
            if(i==3){
                assert(get<uint32_t>(m.get(),4)==1&&get<uint32_t>(m.get(),16+12)==0);
                assert(get<uint32_t>(m.get(),16+0x80+4)==4&&get<uint32_t>(m.get(),16+0x80+8)==0x112);
                assert(get<uint32_t>(m.get(),16+0x80+20)==6);
                const auto vertex=16+get<uint32_t>(m.get(),16+0x80);
                const float xy[4][2]={{14,-18},{14,-30},{26,-30},{26,-18}};
                for(unsigned j=0;j<4;++j){
                    assert(get<float>(m.get(),vertex+j*32)==xy[j][0]);
                    assert(get<float>(m.get(),vertex+j*32+4)==xy[j][1]);
                }
                // Indici reali dopo parser endian: entrambe le pose devono
                // essere orarie, cioè area orientata positiva nel framebuffer Y-down.
                const auto index=16+get<uint32_t>(m.get(),16+0x80+16);
                const uint16_t expected[6]={0,2,1,0,3,2};
                // Derivazione indipendente del SetView stock (Tan tabella 4096).
                const double scale=320.0/(std::tan(5.0*6.283185307179586/4096.0)*3900.0);
                for(double shift:{0.0,24.0}){
                    double px[4][2]{};
                    for(unsigned j=0;j<4;++j){px[j][0]=320+(xy[j][0]+shift-32)*scale;px[j][1]=240-(xy[j][1]+24)*scale;}
                    for(unsigned tri=0;tri<2;++tri){unsigned id[3]{};
                        for(unsigned k=0;k<3;++k){id[k]=get<uint16_t>(m.get(),index+2*(3*tri+k));assert(id[k]==expected[3*tri+k]);}
                        const auto* a=px[id[0]];const auto* b=px[id[1]];const auto* c=px[id[2]];
                        const double area=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
                        assert(area>16000&&area<17000);
                    }
                }
                Raw truncated(copy_model_section(span.data,span.size-1));assert(!truncated);
            }else assert(get<uint32_t>(m.get(),16+0x80+4)==3);
        }
        assert(!map_plan(dat.data(),dat.size()-1,false,p));
        assert(map_plan(bin.data(),bin.size(),true,p,false));
        assert(p.groups[0].entries.size()==7&&p.groups[1].entries.size()==1);
        for(unsigned i=0;i<7;++i){auto span=p.groups[0].entries[i];
            if(i==3){View v(span.data,span.size);uint32_t n=0,id=0;assert(span.size==8&&v.le32(0,n)&&n==1&&v.le32(4,id)&&id==key);}
            else assert(!span.data&&!span.size);
        }
        auto motion=p.groups[1].entries[0];
        auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(motion.data,motion.size);
        assert(m&&m->frames==24&&m->bones==1&&m->keys[0].channels==1&&!m->keys[0].arrays.rotation);
        for(int i=0;i<24;++i){const auto& v=m->keys[0].arrays.translation[i];float want=i<6?0.f:i<18?2.f*(i-5):24.f;
            assert(v.x==want&&v.y==0&&v.z==0);}
        ::operator delete(m);
        assert((!build_motion_copy<Motion,Bone,Vec,Angles>(motion.data,motion.size-1)));
        assert(!map_plan(bin.data(),bin.size()-1,true,p,false));
    }
    const auto demo=read(root+"/Media/Title/playdemo00.dat");DemoPlan d{};
    assert(demo_plan(demo.data(),demo.size(),d)&&d.mission==0x5A&&d.entries.size()==1&&d.entries[0].frames==180);
    assert(d.entries[0].cameras==112&&d.entries[0].cameraCount==1&&d.players.size()==1&&d.players[0].size==60);
    uint16_t rec[4]{};assert(demo_input_to_native(demo.data()+104,8,rec));
    assert(rec[0]==(0x8000|180)&&!rec[1]&&!rec[2]&&!rec[3]);
    View v(demo.data(),demo.size());uint32_t frames=0,mode=0;
    assert(v.le32(112,frames)&&frames==180&&v.le32(120,mode)&&mode==4);
    assert(!demo_plan(demo.data(),demo.size()-1,d));
    std::puts("JET2_TITLE_VISUAL_FIXTURE_HOST PASS: five original title parser pairs, slot3 front-facing CW quad/BC1, bounded motion and 180 frame demo");
}
