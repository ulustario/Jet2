#include "JSRF/Files/Xbox360Demo.hpp"
#include "JSRF/Files/Xbox360Map.hpp"
#include "JSRF/Files/Xbox360Motion.hpp"
#include <cstring>
#include <cmath>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
static std::vector<uint8_t> read(const std::string& path){
    std::ifstream f(path,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),{}};
}
int main(int argc,char** argv){
    assert(argc==2);const std::string root=argv[1];
    const auto marker=read(root+"/synthetic_title_menu_input.id");
    assert(std::string(marker.begin(),marker.end())=="JET2_TITLE_MENU_INPUT_FIXTURE_V1\n");
    constexpr uint32_t colors[]={0xFF224466,0xFF336699,0xFF4488CC};
    for(auto lang:{"Title","TitleE","TitleF","TitleG","TitleS"}){
        auto dat=read(root+"/Media/Title/"+lang+".dat");MapPlan p{};
        assert(map_plan(dat.data(),dat.size(),false,p));
        assert(p.groups.size()==2&&p.groups[0].entries.size()==1&&p.groups[1].entries.size()==7);
        PlayerTexturePlan t{};const auto tex=p.groups[0].entries[0];
        assert(player_texture_plan(tex.data,tex.size,t)&&t.width==4&&t.pixelBytes==8);
        for(unsigned i=0;i<7;++i){
            const auto m=p.groups[1].entries[i];
            uint8_t* copy=copy_model_section(m.data,m.size);assert(copy);
            // Il percorso titolo originale usa SetProjection(0xB6) e
            // LookAt(32,-24,-3900). Verifica frustum e winding del dato
            // dopo conversione reale, non un renderer host sostitutivo.
            uint32_t mesh[8]{};
            std::memcpy(mesh,copy+16+128,sizeof mesh);
            const unsigned vcount=i<4?3:4,icount=i<4?3:6;
            assert(mesh[0]==160&&mesh[1]==vcount&&mesh[2]==0x112&&mesh[3]==32&&
                   mesh[4]==160+vcount*32&&mesh[5]==icount);
            float verts[4][8]{};uint16_t idx[6]{};
            std::memcpy(verts,copy+16+mesh[0],vcount*32);
            std::memcpy(idx,copy+16+mesh[4],icount*2);
            const float scale=320.f/(3900.f*std::tan(80.f*2.f*3.14159265358979323846f/65536.f));
            for(unsigned k=0;k<vcount;++k){
                const float sx=320.f+scale*(verts[k][0]-32.f);
                const float sy=240.f-scale*(verts[k][1]+24.f);
                assert(sx>10&&sx<630&&sy>10&&sy<470&&verts[k][2]==0&&verts[k][5]==-1);
                if(i>=4){assert(verts[k][0]==44.f||verts[k][0]==54.f);
                    const float top=-10.f-12.f*float(i-4);
                    assert(verts[k][1]==top||verts[k][1]==top-4.f);}
            }
            for(unsigned j=0;j<icount;j+=3){
                assert(idx[j]<vcount&&idx[j+1]<vcount&&idx[j+2]<vcount);
                const auto& a=verts[idx[j]];const auto& b=verts[idx[j+1]];const auto& c=verts[idx[j+2]];
                const float z=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
                assert(z<0); // verso -Z rivolto al vero osservatore
            }
            uint32_t off=0,count=0;
            std::memcpy(&off,copy+16+4,4);std::memcpy(&count,copy+16+0x6C,4);
            if(i<4)assert(!off&&!count);
            else{
                assert(off>128&&off%4==0&&count==1&&off+20<=m.size-16);
                uint32_t color=0;std::memcpy(&color,copy+16+off,4);
                assert(color==colors[i-4]);
                float power=0;std::memcpy(&power,copy+16+off+16,4);
                assert(power==1.f);
                assert(!copy_model_section(m.data,m.size-1)); // material troncato
            }
            ::operator delete(copy);
        }
        assert(!map_plan(dat.data(),dat.size()-1,false,p));
        // La state machine deve raggiungere WaitForPress esattamente a
        // frame62: 61 tick WaitOneSecond + ultimo frame1 della motion.
        const auto bin=read(root+"/Media/Title/"+lang+".bin");
        assert(map_plan(bin.data(),bin.size(),true,p,false));
        assert(p.groups.size()==2&&p.groups[0].entries.size()==7&&p.groups[1].entries.size()==1);
        for(const auto& part:p.groups[0].entries)assert(!part.data&&!part.size);
        const auto motion=p.groups[1].entries[0];View mv(motion.data,motion.size);
        MotionHeader mh{};BoneHeader bh{};
        assert(motion_header(mv,mh)&&mh.frames==2&&mh.bones==1&&mh.channels==1&&bone_header(mv,mh,0,bh)&&bh.channels==1);
        float tr=0;assert(mv.f32(bh.translation+12,tr)&&tr==0.125f);
        assert(!map_plan(bin.data(),bin.size()-1,true,p,false));
    }
    auto bytes=read(root+"/Media/Title/playdemo00.dat");DemoPlan d{};
    assert(bytes.size()==160&&demo_plan(bytes.data(),bytes.size(),d)&&d.mission==0x5A);
    assert(d.entries.size()==1&&d.entries[0].frames==180&&d.entries[0].players[0]==52&&
           d.entries[0].cameras==112&&d.entries[0].cameraCount==1&&d.players.size()==1&&d.players[0].size==60);
    assert(d.cameraArrays.size()==1&&d.cameraArrays[0].size==48&&d.keys.empty());
    uint16_t run[4]{};assert(demo_input_to_native(bytes.data()+104,8,run));
    assert(run[0]==(0x8000|180)&&!run[1]&&!run[2]&&!run[3]);
    View v(bytes.data(),bytes.size());uint32_t val=0;
    assert(v.le32(112,val)&&val==180&&v.le32(120,val)&&val==4);
    assert(!demo_plan(bytes.data(),bytes.size()-1,d));
    bytes[105]=0;assert(!demo_plan(bytes.data(),bytes.size(),d));
    std::puts("JET2_TITLE_MENU_INPUT_FIXTURE_HOST PASS: native parser, 180 tick demo/camera, neutral preset and five valid language material sets, front faces and visible non-overlapping menu rectangles");
}
