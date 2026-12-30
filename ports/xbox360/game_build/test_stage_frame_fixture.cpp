// Host regression uses the same bounded original native stage/model/texture
// readers already verified in the loader; no GPU or original asset.
#include "JSRF/Files/Xbox360StageExtras.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int argc,char** argv){
    using namespace jet2::xbox360::disc;
    assert(argc==3);
    for(unsigned i=0;i<2;++i){
        std::ifstream in(argv[i+1],std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(in)),{});
        assert(bytes.size()==392);
        StageSetPlan plan;
        assert(stage_modelset_plan(bytes.data(),bytes.size(),2,plan));
        assert(plan.models.size()==1&&plan.textures.size()==1);
        const auto& m=plan.models[0];assert(m.kind==1&&m.model==i&&m.mode==2&&m.keysSize==8);
        View key(m.keys,m.keysSize);uint32_t count=0,id=0;
        assert(key.le32(0,count)&&count==1&&key.le32(4,id)&&id==0xD2000001+i);
        auto* model=copy_model_section(m.mesh,m.meshSize);assert(model);
        // Il primo vettore del nodo è la traslazione consumata da TranslateCoord.
        float translation[3]{};
        std::memcpy(translation,model+16+0x20,sizeof translation);
        assert(translation[0]==0&&translation[1]==0&&translation[2]==0);
        ::operator delete(model);
        View data(m.mesh,m.meshSize);
        uint32_t v=0,flags=0,stride=0,ic=0;
        assert(data.le32(16+0x80+4,v)&&v==4&&data.le32(16+0x80+8,flags)&&flags==0x112);
        assert(data.le32(16+0x80+12,stride)&&stride==32&&data.le32(16+0x80+20,ic)&&ic==6);
        // FOV orizzontale 90°, z=4, centro (320,240): 80 pixel per unità.
        uint32_t first=0;assert(data.le32(16+0x80,first));
        for(unsigned j=0;j<4;++j){
            float x=0,y=0,z=0;
            const auto at=16+first+j*stride;
            assert(data.floating(at,Order::Little,x)&&data.floating(at+4,Order::Little,y)&&data.floating(at+8,Order::Little,z));
            assert(z==0&&320+80*(x+translation[0])==160+200*i+(j>=2?120:0));
            assert(240-80*(y+translation[1])==((j==1||j==2)?300:180));
        }
        PlayerTexturePlan t{};assert(player_texture_plan(plan.textures[0].data,plan.textures[0].size,t));
        assert(t.key==id&&t.width==4&&t.levels==1&&t.pixelBytes==8);
        View pixel(t.pixels,t.pixelBytes);uint16_t color=0;uint32_t selectors=1;
        assert(pixel.le16(0,color)&&color==(i==0?0xf800:0x07e0)&&pixel.le32(4,selectors)&&!selectors);
    }
    std::puts("JET2_STAGE_FRAME_FIXTURE_HOST PASS: two native bounded stage/model/BC1 records");
}
