// Host reale dei parser della seconda parte preload, nessun asset commerciale.
#include "JSRF/Files/Xbox360Effect.hpp"
#include "JSRF/Files/Xbox360Objects.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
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
struct Vec {float x,y,z;};
struct Angles {short x,y,z;};
struct Bone {uint32_t channels;struct {Vec* translation;Angles* rotation;Vec* scale;} arrays;};
struct Motion {uint8_t channels,bones;short frames;Bone* keys;};
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
template<class T>T get(const void* p,size_t at){T v{};std::memcpy(&v,static_cast<const uint8_t*>(p)+at,sizeof v);return v;}
int main(int argc,char** argv){
    assert(argc==2);std::string root=argv[1];
    auto file=[&](const std::string& path){return read(root+"/"+path);};
    for(unsigned i=0;i<2;++i){
        std::string prefix=i?"Media/Effect/ptcl01":"Media/Effect/ptcl_ply";
        unsigned n=i?12:37;auto dat=file(prefix+".dat");auto bin=file(prefix+".bin");
        EffectDatPlan p;assert(effect_dat_plan(dat.data(),dat.size(),i,n,p)&&p.records.size()==n&&p.stageTextures.size()==2*i);
        for(unsigned j=0;j<n;++j){
            auto& r=p.records[j];assert(r.params.size()==1&&r.textures.size()==1&&r.models.empty());
            Bytes native(0x66C);assert(effect_params_native(r.params[0],native.data()));
            assert(get<float>(native.data(),0x110)==1.0f&&get<int>(native.data(),0x21C)==30);
            assert(get<unsigned>(native.data(),0x64C)==0&&get<unsigned>(native.data(),0x650)==0xFFFFFFFF);
            PlayerTexturePlan t{};assert(player_texture_plan(r.textures[0].data,r.textures[0].size,t)&&t.width==4&&t.pixelBytes==8);
        }
        // Le tabelle BIN hanno due liste vuote per ciascun record (point sprite).
        std::vector<EffectBinRecordPlan> b;assert(effect_bin_plan(bin.data(),bin.size(),n,b)&&b.size()==n);
        for(auto& r:b)assert(r.keys.empty()&&r.motions.empty());
        assert(!effect_dat_plan(dat.data(),dat.size(),i,n+1,p));
        assert(!effect_bin_plan(bin.data(),bin.size()-1,n,b));
    }
    for(unsigned i=0;i<2;++i){auto bytes=file(i?"Media/Sounds/SE/se_pple.dat":"Media/Sounds/SE/se_stg01.dat");
        bank::WaveEntry waves[44]{};uint32_t n=0,want=i?31:41;
        assert(bank::parse(bytes.data(),bytes.size(),waves,want,n)&&n==want);
        for(unsigned j=0;j<n;++j)assert(waves[j].tag==1&&waves[j].channels==1&&waves[j].rate==22050&&waves[j].bits==16);
        assert(!bank::parse(bytes.data(),bytes.size()-1,waves,want,n));
    }
    auto pb=file("Media/People/People01.bin"),pd=file("Media/People/People01.dat");MapPlan p;
    assert(map_plan(pb.data(),pb.size(),true,p,true,false,true)&&p.groups.size()==3);
    for(unsigned j=1;j<=2;++j){auto r=p.groups[j].entries[0];auto* m=build_motion_copy<Motion,Bone,Vec,Angles>(r.data,r.size);assert(m&&m->frames==2);::operator delete(m);}
    assert(map_plan(pd.data(),pd.size(),false,p)&&p.groups[1].entries.size()==1);
    auto r=p.groups[1].entries[0];Raw pm(copy_model_section(r.data,r.size));assert(pm);
    assert(!map_plan(pd.data(),pd.size()-1,false,p));
    auto cb=file("Media/StgObj/CarObj01.bin"),cd=file("Media/StgObj/CarObj01.dat");
    assert(object_bin_plan(cb.data(),cb.size(),true,p)&&p.groups.size()==7);
    auto tr=p.groups[0].entries[0];assert(car_track_valid(tr.data,tr.size));
    assert(!car_track_valid(tr.data,tr.size-1));
    assert(object_dat_plan(cd.data(),cd.size(),true,p)&&p.groups.size()==4);
    for(unsigned j=2;j<=3;++j){auto r=p.groups[j].entries[0];Raw m(copy_model_section(r.data,r.size));assert(m);}
    assert(!object_dat_plan(cd.data(),cd.size()-1,true,p));
    std::puts("JET2_TITLE_PRELOAD_ACTORS_FIXTURE_HOST PASS: effect6/1, silent SE52/50, People01 and CarObj01");
}
