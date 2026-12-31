// Dati originali sintetici: il parser del gioco deve accettare missione,
// preset e due run distinti, senza istanziare un giocatore nel test host.
#include "JSRF/Files/Xbox360Demo.hpp"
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
struct RawDelete {void operator()(void* p) const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const void* p,size_t at){T value{};std::memcpy(&value,static_cast<const uint8_t*>(p)+at,sizeof value);return value;}
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    assert(argc==2);const std::string root=argv[1];
    auto file=[&](const char* path){return read(root+"/"+path);};
    const auto marker=file("synthetic_title_replay.id");
    assert(std::string(marker.begin(),marker.end())=="JET2_TITLE_REPLAY_FIXTURE_V1\n");
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
    const auto movement=file("synthetic_title_movement.id");
    assert(std::string(movement.begin(),movement.end())=="JET2_TITLE_MOVEMENT_FIXTURE_V1\n");
#endif
    auto mission=file("Media/Mission/mssn0090.bin");MissionBinPlan plan{};
    assert(mission_bin_plan(mission.data(),mission.size(),plan));Bytes native(mission.size());
    assert(normalize_mission_bin(mission.data(),mission.size(),plan,native.data()));
    assert(get<uint32_t>(native.data(),0)==0x10000&&get<uint32_t>(native.data(),0x14)==0x2A&&get<uint32_t>(native.data(),0x21C)==1);
    const auto res=get<uint32_t>(native.data(),0x34),cmd=get<uint32_t>(native.data(),0x174);
    assert(get<uint32_t>(native.data(),0x38)==1&&get<uint32_t>(native.data(),0x178)==1);
    assert(res==0x220&&cmd==res+0x20&&get<uint32_t>(native.data(),res)==2);
    for(size_t off=4;off<0x20;off+=4)assert(get<uint32_t>(native.data(),res+off)==0);
    for(size_t off=0;off<16;off+=4)assert(get<uint32_t>(native.data(),cmd+off)==0);
    assert(get<uint32_t>(native.data(),cmd+16)==72&&get<int32_t>(native.data(),cmd+24)==-1);
    for(size_t off=20;off<0x54;off+=4)if(off!=24)assert(get<uint32_t>(native.data(),cmd+off)==0);
    assert(!mission_bin_plan(mission.data(),mission.size()-1,plan));
    auto bad=mission;bad[res]=0xff;assert(!mission_bin_plan(bad.data(),bad.size(),plan));
    bad=mission;bad[0x174]=0x20; // overlap command offset with resource record
    assert(!mission_bin_plan(bad.data(),bad.size(),plan));
    auto demo=file("Media/Title/playdemo00.dat");DemoPlan d{};
    assert(demo_plan(demo.data(),demo.size(),d)&&d.mission==0x5A&&d.chars[0]==1&&d.chars[1]==0&&d.chars[2]==0&&d.chars[3]==0);
    assert(d.entries.size()==1&&d.entries[0].frames==60&&d.entries[0].players[0]==52&&d.entries[0].cameras==120&&d.entries[0].cameraCount==1);
    assert(d.players.size()==1&&d.players[0].offset==52&&d.players[0].size==68);
    assert(d.cameraArrays.size()==1&&d.cameraArrays[0].size==48&&d.keys.empty());
    View view(demo.data(),demo.size());uint32_t val=0;float coord=0;
    assert(view.le32(52,val)&&val==1&&view.le32(52+44,val)&&val==52&&view.f32(52+12,coord)&&coord==1.f);
    assert(view.f32(52+16,coord)&&coord==0.f&&view.f32(52+20,coord)&&coord==-1.f);
    uint16_t records[8]{};assert(demo_input_to_native(demo.data()+104,16,records));
    assert(records[0]==8&&records[4]==(0x8000|12));
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
    assert(records[1]==0x7fff);
    for(unsigned i=0;i<8;++i)if(i!=0&&i!=1&&i!=4)assert(!records[i]);
#else
    for(unsigned i=0;i<8;++i)if(i!=0&&i!=4)assert(!records[i]);
#endif
    assert(!demo_plan(demo.data(),demo.size()-1,d));
    bad=demo;bad[113]=0;assert(!demo_plan(bad.data(),bad.size(),d)); // missing terminal bit
    bad=demo;bad[104]=0;assert(!demo_plan(bad.data(),bad.size(),d)); // zero run length
    for(unsigned i=0;i<2;++i){
        auto bytes=file(i?"Media/Player/Beat.bin":"Media/Player/NSizeCom.bin");
        AnimationRecord st{},ta{},motions[329]{},ca[4]{};
        assert(player_parameter_records(bytes.data(),bytes.size(),st,ta)&&st.data);
        Raw stats(copy_player_stats(st.data,st.size));assert(stats&&get<int>(stats.get(),0)==(i?137:101));
        assert(animation_sections(bytes.data(),bytes.size(),1,2,motions,ca));
        if(!i){assert(ta.data);for(auto id:{0x4C,0x55,0x56,0x105})assert(motions[id].data);}
        else assert(!ta.data);
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
        if(!i)for(auto id:{0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x41,0x42,0x43,0x44,0x4D,0x4E,0x4F,0x50,0x5D,0x5E})
            assert(motions[id].data);
#endif
        assert(!player_parameter_records(bytes.data(),bytes.size()-1,st,ta));
    }
    auto dat=file("Media/Player/Beat.dat");std::vector<PlayerDatRecord> rec;assert(player_dat_records(dat.data(),dat.size(),rec));
    unsigned models=0,textures=0,keys=0;for(auto&r:rec){
        if(r.kind==PlayerDatKind::Model){Raw m(copy_model_section(r.data,r.size));assert(m&&get<uint32_t>(m.get(),4)==19);++models;}
        if(r.kind==PlayerDatKind::PartKeys){Raw k(reinterpret_cast<uint8_t*>(copy_player_part_keys(r.data,r.size)));assert(k&&get<uint32_t>(k.get(),0)==1);++keys;}
        if(r.kind==PlayerDatKind::Texture){PlayerTexturePlan t{};assert(player_texture_plan(r.data,r.size,t)&&t.width==4);++textures;}
    }assert(models==4&&textures==2&&keys==4);
    for(unsigned i=0;i<2;++i){auto bytes=file(i?"Media/Sounds/SE/pv_beat.dat":"Media/Sounds/SE/p_cmn.dat");bank::WaveEntry waves[36]{};uint32_t count=0;unsigned want=i?26:36;
        assert(bank::parse(bytes.data(),bytes.size(),waves,want,count)&&count==want);
        for(unsigned j=0;j<count;++j){auto w=waves[j];assert(w.tag==1&&w.channels==1&&w.rate==22050&&w.bits==16&&w.bytes==300);
            View riff(bytes.data()+w.fileAt,w.bytes);uint32_t sz=0;assert(riff.le32(40,sz)&&sz==256);
            for(unsigned k=44;k<w.bytes;++k)assert(bytes[w.fileAt+k]==0);}
        assert(!bank::parse(bytes.data(),bytes.size()-1,waves,want,count));
    }
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
    std::puts("JET2_TITLE_MOVEMENT_FIXTURE_HOST PASS: native command, half-stick then neutral, synthetic skate/coast motions");
#else
    std::puts("JET2_TITLE_REPLAY_FIXTURE_HOST PASS: native mission resource/CMD72, two neutral runs, player models/stats/motions, silent banks");
#endif
}
