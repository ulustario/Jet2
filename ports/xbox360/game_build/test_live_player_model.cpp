// Verifica i veri parser disc->native su tutti i cinque modelli del player.
#include "JSRF/Files/Xbox360PlayerTexture.hpp"
#include "JSRF/Files/Xbox360Model.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete{void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const void* p,size_t at){T v{};std::memcpy(&v,static_cast<const uint8_t*>(p)+at,sizeof v);return v;}
int main(int argc,char** argv){
    assert(argc==2);std::ifstream f(argv[1],std::ios::binary);assert(f);
    Bytes dat{std::istreambuf_iterator<char>(f),{}};
    std::vector<PlayerDatRecord> rec;assert(player_dat_records(dat.data(),dat.size(),rec));
    constexpr unsigned slots[]={0,1,2,5,9};unsigned keys=0,models=0,textures=0;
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
        for(unsigned i=0;i<18;++i){
            assert(get<uint32_t>(p,i*0x80+4)==0&&get<uint32_t>(p,i*0x80+0x6C)==0);
            assert(get<uint32_t>(p,i*0x80+0x60)==(i<17?(i+1)*0x80:0));
        }
        constexpr size_t node=18*0x80;
        auto mesh=get<uint32_t>(p,node);assert(get<uint32_t>(p,mesh+8)==0x1218&&get<uint32_t>(p,mesh+12)==48);
        auto verts=get<uint32_t>(p,mesh);assert(get<uint32_t>(p,mesh+4)==3&&get<uint32_t>(p,mesh+20)==3);
        for(unsigned i=0;i<3;++i)assert(get<uint32_t>(p,verts+48*i+16)==0x100);
        auto idx=get<uint32_t>(p,mesh+16);for(unsigned i=0;i<3;++i)assert(get<uint16_t>(p,idx+i*2)==i);
        const auto mat=get<uint32_t>(p,node+4);
        assert(mat%4==0&&mat+20==r.size-16&&get<uint32_t>(p,node+0x6C)==1&&get<uint32_t>(p,node+0x70)==0&&get<uint32_t>(p,node+0x74)==0);
        assert(get<uint32_t>(p,mat)==0xFFFFFFFF&&get<uint32_t>(p,mat+4)==0x00FFFFFF&&get<uint32_t>(p,mat+8)==0x00FFFFFF&&get<uint32_t>(p,mat+12)==0&&get<float>(p,mat+16)==1.0f);
        // Il parser rifiuta il materiale troncato invece di lasciare un indice -1.
        Raw truncated(copy_model_section(r.data,r.size-1));assert(!truncated);
        ++models;
    }else if(r.kind==PlayerDatKind::Texture){PlayerTexturePlan t{};assert(player_texture_plan(r.data,r.size,t)&&t.width==4);++textures;}
    assert(keys==5&&models==5&&textures==2);
    assert(!player_dat_records(dat.data(),dat.size()-1,rec));
    std::puts("JET2_LIVE_PLAYER_MODEL_HOST PASS: five weighted models, neutral PackedMaterial, native parser, bounded rejection");
}
