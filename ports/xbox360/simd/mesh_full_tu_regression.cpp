// Compila contro i veri header del motore e collega la TU MeshLists intera,
// senza FixtureVertexLighting o globali grafici sostitutivi.
#include <xtl.h>
#include "DrawObjects.hpp"
#include "MMath.hpp"
#include "fvf_fetch.hpp"
#include "../gpu/xenos_render_state.hpp"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>

static uint32_t bits(float v){uint32_t u;memcpy(&u,&v,4);return u;}
static float num(uint32_t u){float f;memcpy(&f,&u,4);return f;}
static void near(float v,float expected){assert(fabsf(v-expected)<0.00005f*(1+fabsf(expected)));}
extern "C" int jet2_mesh_full_tu_regression(){
    using namespace jet2::xbox360;
#if __SIZEOF_POINTER__==4
    static_assert(sizeof(MeshDescription)==0x20 && sizeof(BufferEntry)==0x20);
#endif
    // Tre vertici con peso, indicizzazione osso nativa, normale e ARGB/UV.
    // La copia FVF prepara la memoria destinazione; SkinVertices aggiorna
    // solo posizione/normale, lasciando colore e UV pronti per il renderer.
    constexpr DWORD weighted_format=0x1158,draw_format=0x152;
    alignas(16) uint32_t weighted[3][11]={
        {bits(0),bits(0),bits(0),bits(1),0xABCD0100,bits(0),bits(0),bits(1),0xFF123456,bits(0),bits(0)},
        {bits(1),bits(0),bits(0),bits(0.5f),0xABCD0100,bits(0),bits(0),bits(1),0x804080C0,bits(1),bits(0)},
        {bits(0),bits(1),bits(0),bits(0),0xABCD0100,bits(0),bits(0),bits(1),0x7FA0B0C0,bits(0),bits(1)}
    };
    WORD native_indices[3]={0,1,2};
    MeshDescription mesh{reinterpret_cast<BYTE*>(weighted),3,weighted_format,sizeof(weighted[0]),native_indices,3,0,0};
    uint32_t draw_words[3][9]{};
    assert(ConvertMeshVertices(nullptr,&draw_words[0][0],draw_format,&mesh,0)==0);
    alignas(16) float bones[2][16]={
        {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
        {2,0,0,0,0,2,0,0,0,0,2,0,2,4,0,1}};
    SkinVertices(reinterpret_cast<float*>(draw_words),reinterpret_cast<float*>(weighted),&bones[0][0],3,sizeof(weighted[0]));
    const float positions[3][3]={{0,0,0},{2.5f,2,0},{2,6,0}};
    for(unsigned v=0;v<3;++v){
        for(unsigned j=0;j<3;++j)near(num(draw_words[v][j]),positions[v][j]);
        near(num(draw_words[v][5]),v==0?1:v==1?1.5f:2);
        assert(draw_words[v][6]==weighted[v][8]);
        assert(draw_words[v][7]==weighted[v][9] && draw_words[v][8]==weighted[v][10]);
    }
    // Controllo geometrico attraverso vera unità MMath, non funzione mock.
    D3DVECTOR a{num(draw_words[0][0]),num(draw_words[0][1]),num(draw_words[0][2])};
    D3DVECTOR b{num(draw_words[1][0]),num(draw_words[1][1]),num(draw_words[1][2])};
    near(vDistSquared(&a,&b),10.25f);

    float expanded[3][16]{};
    fvf::FetchInfo info;
    assert(fvf::expand_fixed_fvf(draw_format,draw_words,sizeof(draw_words),3,sizeof(draw_words[0]),
                                &expanded[0][0],3*16,info));
    constexpr uint16_t mask=(1u<<0)|(1u<<2)|(1u<<3)|(1u<<9); // host LayoutFromFvf
    assert(info.attributes==mask&&info.stride_bytes==64&&info.vertex_count==3);
    for(unsigned v=0;v<3;++v){
        for(unsigned j=0;j<3;++j)near(expanded[v][j],positions[v][j]);
        near(expanded[v][3],1);near(expanded[v][4],0);near(expanded[v][5],0);near(expanded[v][6],num(draw_words[v][5]));near(expanded[v][7],1);
        uint32_t c=weighted[v][8];near(expanded[v][8],((c>>16)&255)/255.0f);
        near(expanded[v][9],((c>>8)&255)/255.0f);near(expanded[v][10],(c&255)/255.0f);near(expanded[v][11],(c>>24)/255.0f);
        near(expanded[v][12],num(weighted[v][9]));near(expanded[v][13],num(weighted[v][10]));
        near(expanded[v][14],0);near(expanded[v][15],1);
    }
    graphics::VertexLayout gpu_layout;
    assert(graphics::vertex_layout(info.attributes,info.stride_bytes,16,gpu_layout));
    assert(gpu_layout.count==4 && gpu_layout.binding.stride==64);
    for(unsigned i=0;i<4;++i){assert(gpu_layout.attributes[i].location==i && gpu_layout.attributes[i].offset==i*16);}
    uint32_t indices[3]{native_indices[0],native_indices[1],native_indices[2]};
    graphics::IndexInfo index;
    assert(graphics::index_info(indices,3,3,index)&&index.bytes==6);
    uint16_t narrow[3]{};
    assert(graphics::narrow_indices(indices,3,3,narrow,3));
    assert(memcmp(narrow,native_indices,sizeof(native_indices))==0);
    // Il fetch non accetta buffer troncati, capacità corta, overlap o input
    // ancora pesato (che richiede skinning/vertex declaration).
    assert(!fvf::expand_fixed_fvf(draw_format,draw_words,sizeof(draw_words)-1,3,36,&expanded[0][0],48,info));
    assert(!fvf::expand_fixed_fvf(draw_format,draw_words,sizeof(draw_words),3,36,&expanded[0][0],47,info));
    assert(!fvf::expand_fixed_fvf(draw_format,draw_words,sizeof(draw_words),3,36,reinterpret_cast<float*>(draw_words),48,info));
    assert(!fvf::expand_fixed_fvf(weighted_format,weighted,sizeof(weighted),3,44,&expanded[0][0],48,info));
    // XYZRHW, specular, texture dimensione diversa, e padding.
    alignas(16) uint32_t rhw[8]={bits(1),bits(2),bits(3),bits(0.5f),0xA0102030,bits(0.75f),0xDEADBEEF,0xDEADBEEF};
    float expandedRhw[12]{};
    assert(fvf::expand_fixed_fvf(0x30184,rhw,sizeof(rhw),1,32,expandedRhw,12,info));
    assert(info.attributes==((1u<<0)|(1u<<4)|(1u<<9))&&info.stride_bytes==48);
    near(expandedRhw[3],0.5f);near(expandedRhw[4],16/255.0f);near(expandedRhw[7],160/255.0f);
    near(expandedRhw[8],0.75f);near(expandedRhw[9],0);near(expandedRhw[11],1);
    std::puts("FULL MESH TU PASS: native MeshLists+MMath, real desktop FVF fetch, GPU layout and index adapter");
    return 0;
}
#ifndef JET2_MESH_FULL_TEST_NO_MAIN
int main(){return jet2_mesh_full_tu_regression();}
#endif
