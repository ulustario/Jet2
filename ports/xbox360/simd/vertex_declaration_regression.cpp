// Usa il parser e fetch originali host estratti dal preparatore.
#include "vertex_declaration_fetch.hpp"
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
    std::puts("VERTEX DECLARATION PASS: real host parser, multi-stream packed/short/byte/float, constants, Vulkan layout");
    return 0;
}
#ifndef JET2_VERTEX_DECL_TEST_NO_MAIN
int main(){return jet2_vertex_declaration_regression();}
#endif
