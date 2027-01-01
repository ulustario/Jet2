#include "JSRF/Files/Xbox360StageBin.hpp"
#include "JSRF/Files/Xbox360StageExtras.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include <cstring>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
struct RawDelete {void operator()(void* p)const{::operator delete(p);}};
using Raw=std::unique_ptr<uint8_t,RawDelete>;
template<class T>T get(const uint8_t* p,size_t at){T v{};std::memcpy(&v,p+at,sizeof v);return v;}
Bytes read(const char* path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){
    assert(argc==7);
    const auto old=read(argv[1]),bytes=read(argv[2]);
    assert(bytes.size()==old.size()+4*0x50);
    Raw native(copy_stage_bin(bytes.data(),bytes.size())),prior(copy_stage_bin(old.data(),old.size()));assert(native&&prior);
    auto* p=native.get();auto* q=prior.get();
    const auto visual=get<uint32_t>(p,16),group=visual+get<uint32_t>(p,visual);
    const auto objects=visual+get<uint32_t>(p,group),oldobjects=visual+get<uint32_t>(q,group);
    assert(get<uint32_t>(p,24)==4&&get<uint32_t>(q,24)==2&&get<uint32_t>(p,group+4)==4&&get<uint32_t>(q,group+4)==2&&objects==old.size());
    assert(!std::memcmp(p+objects,q+oldobjects,2*0x50));
    for(size_t i=0;i<old.size();++i)if(bytes[i]!=old[i])assert((i>=24&&i<28)||(i>=group&&i<group+8));
    for(unsigned i=0;i<2;++i){
        const auto at=objects+(i+2)*0x50;
        assert(get<int>(p,at+0x40)==int(i+2)&&get<int>(p,at+0x44)==1);
        for(unsigned j=0;j<12;++j)assert(get<float>(p,at+j*4)==(j%5==0?1.f:0.f));
        assert(get<float>(p,at+48)==6&&get<float>(p,at+52)==12&&get<float>(p,at+56)==(i?4.f:-2.f)&&get<float>(p,at+60)==1);
        assert(get<float>(p,at+0x4c)==(i?.375f:.125f));
        const auto prev=read(argv[3+i*2]),set=read(argv[4+i*2]);StageSetPlan base,plan;
        assert(stage_modelset_plan(prev.data(),prev.size(),2,base)&&stage_modelset_plan(set.data(),set.size(),4,plan));
        assert(base.models.size()==1&&base.textures.size()==1&&plan.models.size()==2&&plan.textures.size()==2);
        assert(base.models[0].meshSize==plan.models[0].meshSize&&!std::memcmp(base.models[0].mesh,plan.models[0].mesh,base.models[0].meshSize));
        assert(base.textures[0].size==plan.textures[0].size&&!std::memcmp(base.textures[0].data,plan.textures[0].data,base.textures[0].size));
        const auto& m=plan.models[1];assert(m.kind==1&&m.model==i+2&&m.mode==2&&m.keysSize==8);
        View key(m.keys,m.keysSize);uint32_t count=0,id=0;assert(key.le32(0,count)&&count==1&&key.le32(4,id)&&id==0xD2000003+i);
        Raw model(copy_model_section(m.mesh,m.meshSize));assert(model);
        float sphere[4]{},translation[3]{};std::memcpy(sphere,model.get()+16+0x10,sizeof sphere);std::memcpy(translation,model.get()+16+0x20,sizeof translation);
        assert(sphere[0]==0&&sphere[1]==0&&sphere[2]==0&&sphere[3]==4&&translation[0]==0&&translation[1]==0&&translation[2]==0);
        View mesh(m.mesh,m.meshSize);uint32_t first=0,v=0,flags=0,stride=0,offi=0,ic=0;
        assert(mesh.le32(16+0x80,first)&&mesh.le32(16+0x80+4,v)&&v==4&&mesh.le32(16+0x80+8,flags)&&flags==0x112);
        assert(mesh.le32(16+0x80+12,stride)&&stride==32&&mesh.le32(16+0x80+16,offi)&&mesh.le32(16+0x80+20,ic)&&ic==6);
        for(unsigned j=0;j<4;++j){
            float xyz[6]{};for(unsigned k=0;k<6;++k)assert(mesh.floating(16+first+j*stride+k*4,Order::Little,xyz[k]));
            assert(xyz[0]==(j>=2?3.f:-3.f)&&xyz[1]==(j==1||j==2?2.5f:-2.5f)&&xyz[2]==0&&xyz[3]==0&&xyz[4]==0&&xyz[5]==-1);
        }
        constexpr unsigned inds[]{0,1,2,0,2,3};for(unsigned j=0;j<6;++j){uint16_t index=9;assert(mesh.le16(16+offi+j*2,index)&&index==inds[j]);}
        PlayerTexturePlan texture{};assert(player_texture_plan(plan.textures[1].data,plan.textures[1].size,texture)&&texture.key==id&&texture.width==4&&texture.pixelBytes==16);
        assert((texture.flags&0xffff)==0x206);for(unsigned j=0;j<8;++j)assert(texture.pixels[j]==0x88);
        View px(texture.pixels,texture.pixelBytes);uint16_t color=0;uint32_t sel=1;
        assert(px.le16(8,color)&&color==(i?0xf800:0x001f)&&px.le32(12,sel)&&sel==0);
    }
    assert(!copy_stage_bin(bytes.data(),bytes.size()-1));
    std::puts("JET2_LIVE_SORTED_FIXTURE_HOST PASS: native Stage.bin four objects, old floor untouched, near/far matrices, BC2 alpha");
}
