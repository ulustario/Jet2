#include "JSRF/Files/Xbox360StageExtras.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc,char** argv){
    using namespace jet2::xbox360::disc;assert(argc==3);
    for(unsigned i=0;i<2;++i){
        std::ifstream in(argv[i+1],std::ios::binary);std::vector<char> bytes((std::istreambuf_iterator<char>(in)),{});
        assert(bytes.size()==392);StageSetPlan plan;
        assert(stage_modelset_plan(bytes.data(),bytes.size(),2,plan)&&plan.models.size()==1&&plan.textures.size()==1);
        const auto& m=plan.models[0];assert(m.kind==1&&m.model==i&&m.mode==2&&m.keysSize==8);
        View key(m.keys,m.keysSize);uint32_t count=0,id=0;assert(key.le32(0,count)&&count==1&&key.le32(4,id)&&id==0xD2000001+i);
        auto* model=copy_model_section(m.mesh,m.meshSize);assert(model);
        float translation[3]{},sphere[4]{};
        std::memcpy(translation,model+16+0x20,sizeof translation);std::memcpy(sphere,model+16+0x10,sizeof sphere);
        assert(translation[0]==0&&translation[1]==0&&translation[2]==0);
        assert(sphere[0]==(i?4.f:-4.f)&&sphere[1]==0&&sphere[2]==0&&sphere[3]==9.f);
        ::operator delete(model);
        View data(m.mesh,m.meshSize);uint32_t first=0,v=0,flags=0,stride=0,offi=0,ic=0;
        assert(data.le32(16+0x80,first)&&data.le32(16+0x80+4,v)&&v==4&&data.le32(16+0x80+8,flags)&&flags==0x112);
        assert(data.le32(16+0x80+12,stride)&&stride==32&&data.le32(16+0x80+16,offi)&&data.le32(16+0x80+20,ic)&&ic==6);
        for(unsigned j=0;j<4;++j){
            float p[6]{};for(unsigned k=0;k<6;++k)assert(data.floating(16+first+j*stride+k*4,Order::Little,p[k]));
            const float x=-8.f+8.f*float(i+(j>=2)),z=(j==0||j==3)?-8.f:8.f;
            assert(p[0]==x&&p[1]==0&&p[2]==z&&p[3]==0&&p[4]==1&&p[5]==0);
            assert((p[0]-sphere[0])*(p[0]-sphere[0])+p[2]*p[2]<sphere[3]*sphere[3]);
        }
        constexpr unsigned inds[]{0,1,2,0,2,3};for(unsigned j=0;j<6;++j){uint16_t index=9;assert(data.le16(16+offi+j*2,index)&&index==inds[j]);}
        PlayerTexturePlan t{};assert(player_texture_plan(plan.textures[0].data,plan.textures[0].size,t));
        assert(t.key==id&&t.width==4&&t.levels==1&&t.pixelBytes==8);
        View pixel(t.pixels,t.pixelBytes);uint16_t color=0,end=1;uint32_t selectors=1;
        assert(pixel.le16(0,color)&&color==(i?0xffe0:0x07ff)&&pixel.le16(2,end)&&!end&&pixel.le32(4,selectors)&&!selectors);
    }
    std::puts("JET2_LIVE_FLOOR_FIXTURE_HOST PASS: two native MDLB/BC1 halves, +Y normals and true sphere boundaries");
}
