// Usa il parser e fetch originali host estratti dal preparatore.
#include "vertex_declaration_fetch.hpp"
#include "../game_build/include/native_model_bone_upload.hpp"
#include "../gpu/xenos_render_state.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

static uint32_t bits(float v){uint32_t u;memcpy(&u,&v,4);return u;}
template<class T>static void put(uint8_t* p,T v){memcpy(p,&v,sizeof(T));}
static void near(float v,float expected){assert(std::fabs(v-expected)<0.00005f*(1+std::fabs(expected)));}
extern "C" int jet2_vertex_declaration_regression(){
    using namespace jet2::xbox360;
    constexpr auto reg=[](unsigned type,unsigned n){return uint32_t(0x40000000|(type<<16)|n);};
    const uint32_t tokens[]={0x20000000,reg(0x32,0),0x50010000,reg(0x36,2),reg(0x40,3),
        0x20000001,reg(0x21,5),reg(0x44,6),reg(0x22,9),
        0x8200000c,bits(1),bits(-2),bits(3.5f),bits(4),0xffffffff};
    fvf::Declaration d;
    assert(fvf::parse_vertex_declaration(tokens,sizeof(tokens)/4,d));
    constexpr uint16_t all=(1<<0)|(1<<2)|(1<<3)|(1<<5)|(1<<6)|(1<<9);
    assert(d.layout.attributes==all&&d.layout.streams==3);
    assert(d.layout.slot[2].offset==16&&d.layout.slot[2].stream==0&&d.layout.slot[9].offset==8&&d.layout.slot[9].stream==1);
    assert(d.constants.size()==1&&d.constants[0].first==12&&d.constants[0].second.size()==4);
    near(d.constants[0].second[1],-2);near(d.constants[0].second[2],3.5f);

    // Stream non allineati: copie memcpy sicure, nessun accesso typed
    // disallineato su PPC. I byte UBYTE4 conservano l'ordine logico.
    uint8_t storage0[1+2*24]{},storage1[1+2*16]{};
    uint8_t* s0=storage0+1,*s1=storage1+1;
    const uint32_t packed=(uint32_t(-512)&0x7ff)|(1023u<<11)|((uint32_t(-256)&0x3ff)<<22);
    for(unsigned v=0;v<2;++v){
        auto* p=s0+v*24;put(p,1.0f+v);put(p+4,2.0f+v);put(p+8,3.0f+v);
        put(p+12,0xDEADBEEFu);put(p+16,packed);put(p+20,0x80402010u);
        p=s1+v*16;put(p,int16_t(-32768));put(p+2,int16_t(16384));p[4]=1;p[5]=128;p[6]=200;p[7]=255;
        put(p+8,0.25f+v);put(p+12,0.75f+v);
    }
    fvf::StreamView streams[16]{};streams[0]={s0,48,24};streams[1]={s1,32,16};
    float out[2][24]{};
    fvf::FetchInfo info;
    assert(fvf::expand_vertex_declaration(d,streams,0,2,&out[0][0],48,info));
    assert(info.attributes==all&&info.stride_bytes==96&&info.vertex_count==2);
    for(unsigned v=0;v<2;++v){
        near(out[v][0],1+v);near(out[v][1],2+v);near(out[v][2],3+v);near(out[v][3],1);
        near(out[v][4],-512/1023.0f);near(out[v][5],1);near(out[v][6],-256/511.0f);near(out[v][7],1);
        near(out[v][8],64/255.0f);near(out[v][9],32/255.0f);near(out[v][10],16/255.0f);near(out[v][11],128/255.0f);
        near(out[v][12],-1);near(out[v][13],16384/32767.0f);near(out[v][14],0);near(out[v][15],1);
        near(out[v][16],1/255.0f);near(out[v][17],128/255.0f);near(out[v][18],200/255.0f);near(out[v][19],1);
        near(out[v][20],0.25f+v);near(out[v][21],0.75f+v);near(out[v][22],0);near(out[v][23],1);
    }
    graphics::VertexLayout layout;
    assert(graphics::vertex_layout(info.attributes,info.stride_bytes,16,layout)&&layout.count==6);
    for(unsigned i=0;i<6;++i)assert(layout.attributes[i].location==i&&layout.attributes[i].offset==i*16);
    float one[24]{};
    assert(fvf::expand_vertex_declaration(d,streams,1,1,one,24,info));assert(memcmp(one,out[1],sizeof(one))==0);
    assert(!fvf::expand_vertex_declaration(d,streams,1,2,one,24,info));
    assert(!fvf::expand_vertex_declaration(d,streams,0,2,&out[0][0],47,info));
    // Stream mancante: come host, shader defaults per quelle ATTR.
    streams[1]={};float partial[2][12]{};
    assert(fvf::expand_vertex_declaration(d,streams,0,2,&partial[0][0],24,info));
    assert(info.attributes==((1<<0)|(1<<2)|(1<<3))&&info.stride_bytes==48);
    assert(memcmp(partial[1],out[1],12*sizeof(float))==0);
    streams[1]={s1,31,16};assert(!fvf::expand_vertex_declaration(d,streams,0,2,&out[0][0],48,info));
    streams[1]={s1,32,12};assert(!fvf::expand_vertex_declaration(d,streams,0,1,one,24,info));
    fvf::Declaration invalid;
    assert(!fvf::parse_vertex_declaration(tokens,sizeof(tokens)/4-1,invalid));
    uint32_t malformed[]={reg(0x99,0),0xffffffff};assert(!fvf::parse_vertex_declaration(malformed,2,invalid));
    uint32_t constantOverflow[]={0x820000ff,0,0,0,0,0xffffffff};assert(!fvf::parse_vertex_declaration(constantOverflow,6,invalid));
    uint32_t tessellator[]={0x60000000,0xffffffff};assert(!fvf::parse_vertex_declaration(tessellator,2,invalid));
    // 0x1218: XYZ, peso, PBYTE4, normale, due UV dal layout originale.
    // Due matrici distinte devono essere raggiunte da v2.x/v2.y, NON 0/0.
    const uint32_t weighted[]={0x20000000,reg(0x32,0),reg(0x12,1),reg(0x44,2),
        reg(0x32,3),reg(0x22,4),reg(0x22,5),0xffffffff};
    assert(fvf::parse_vertex_declaration(weighted,sizeof weighted/4,d));
    uint8_t native[2][48]{},upload[2][48]{};
    for(unsigned i=0;i<2;++i){
        put(native[i],3.0f);put(native[i]+12,0.5f);
        put(native[i]+16,i==0?uint32_t(0x00000100):uint32_t(0x00000902));
        put(native[i]+24,1.0f);put(native[i]+32,0.25f);put(native[i]+40,0.75f);
    }
    memcpy(upload,native,sizeof native);
    assert(serialize_model_bone_indices(upload,2,48,0x1218));
    assert(upload[0][16]==0&&upload[0][17]==1&&upload[0][18]==0&&upload[0][19]==0);
    assert(upload[1][16]==2&&upload[1][17]==9&&upload[1][18]==0&&upload[1][19]==0);
    for(unsigned i=0;i<2;++i){
        assert(memcmp(upload[i],native[i],16)==0&&memcmp(upload[i]+20,native[i]+20,28)==0);
        uint32_t cpu;memcpy(&cpu,native[i]+16,4);
        assert(cpu==(i==0?0x00000100:0x00000902));
    }
    streams[0]={&upload[0][0],sizeof upload,48};streams[1]={};
    assert(fvf::expand_vertex_declaration(d,streams,0,2,&out[0][0],48,info));
    near(out[0][8],0);near(out[0][9],1/255.0f);
    near(out[1][8],2/255.0f);near(out[1][9],9/255.0f);
    assert(std::floor(out[0][8]*1024)==0&&std::floor(out[0][9]*1024)==4);
    assert(std::floor(out[1][8]*1024)==8&&std::floor(out[1][9]*1024)==36);
    assert(!serialize_model_bone_indices(upload,2,19,0x1218));
    assert(!serialize_model_bone_indices(upload,SIZE_MAX,48,0x1218));
    assert(serialize_model_bone_indices(nullptr,0,48,0x1218));
    memcpy(upload,native,sizeof native);
    // I tipi PBYTE4 non ossei restano raw: batch 0x1206, shadow 0x1116,
    // altri layout 0x1216/0x100A/0x100C non verificati. Su PPC un DWORD
    // nativo non simmetrico dimostra che non si scambiano le loro lane.
    for(auto flags:{0x112u,0x1206u,0x1116u,0x1216u,0x100au,0x100cu}){
        assert(serialize_model_bone_indices(upload,2,48,flags));
        assert(memcmp(upload,native,sizeof native)==0);
    }
    // Outline 0x1048 ha la stessa lane al byte 16, senza cambiare D3DCOLOR.
    assert(serialize_model_bone_indices(upload,1,24,0x1048));
    assert(upload[0][16]==0&&upload[0][17]==1&&memcmp(upload[0]+20,native[0]+20,4)==0);
    std::puts("MODEL BONE LANES PASS: native CPU values, GPU 0/1 and 2/9, outline, procedural PBYTE4 preserved");
    std::puts("VERTEX DECLARATION PASS: real host parser, multi-stream packed/short/byte/float, constants, Vulkan layout");
    return 0;
}
#ifndef JET2_VERTEX_DECL_TEST_NO_MAIN
int main(){return jet2_vertex_declaration_regression();}
#endif
