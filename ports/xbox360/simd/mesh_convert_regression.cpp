// FVF nativo: conversione/outline reali da MeshLists, poi skinning reale.
#include "MeshConversionFixture.hpp"
#include "MeshCpuFixture.hpp"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>

static FixtureVertexLighting lighting{};
FixtureVertexLighting* g_drawGraphics=&lighting;
void FixtureVertexLighting::ComputeVertexLighting(DWORD* out,float*,float*,const DWORD* in){
    ++calls;
    lastDiffuse=in?in[0]:0xffffffff;
    lastSpecular=in?in[1]:0;
    out[0]=lastDiffuse;out[1]=lastSpecular;
}
static uint32_t bits(float v){uint32_t u;memcpy(&u,&v,4);return u;}
static void near(float v,float expected){assert(fabsf(v-expected)<0.00005f*(1+fabsf(expected)));}
static unsigned sizeOfSet(DWORD flags,unsigned set){const unsigned size[4]={2,3,4,1};return size[(flags>>(16+2*set))&3];}
static DWORD flagsOf(unsigned sets,unsigned variant,bool normal,bool diffuse,bool specular){
    DWORD f=2|(sets<<8)|(normal?0x10:0)|(diffuse?0x40:0)|(specular?0x80:0);
    for(unsigned i=0;i<sets;++i)f|=((variant+i*3)&3)<<(16+2*i);
    return f;
}
static unsigned words(DWORD flags){
    unsigned k=flags&0xe, n=k==2?3:k==6?4:5;
    n+=(flags&0x10)?3:0;n+=(flags&0x40)?1:0;n+=(flags&0x80)?1:0;
    for(unsigned s=0;s<((flags&0xf00)>>8);++s)n+=sizeOfSet(flags,s);
    return n;
}
struct Vertex {
    DWORD position[3],normal[3],diffuse,specular,uv[4][4];
};
static Vertex makeVertex(unsigned v){
    Vertex a{{bits(1.0f+v),bits(-2.0f-v),bits(3.0f+v)},
             {bits(0),bits(1),bits(0)},0x80ABC000+v,0xF1234500+v,{}};
    for(unsigned s=0;s<4;++s)for(unsigned j=0;j<4;++j)a.uv[s][j]=bits(float(100*v+10*s+j+1));
    return a;
}
static void emit(DWORD* dst,const Vertex& v,DWORD flags){
    for(auto x:v.position)*dst++=x;
    if(flags&0x10)for(auto x:v.normal)*dst++=x;
    if(flags&0x40)*dst++=v.diffuse;
    if(flags&0x80)*dst++=v.specular;
    for(unsigned s=0;s<((flags&0xf00)>>8);++s)for(unsigned j=0;j<sizeOfSet(flags,s);++j)*dst++=v.uv[s][j];
}
// Riferimento indipendente: campi sorgenti mancanti, e replicazione
// ciclica delle componenti/set dell'ultimo texcoord disponibile.
static void expected(DWORD* dst,const Vertex& v,DWORD srcFlags,DWORD destFlags){
    for(auto x:v.position)*dst++=x;
    if(destFlags&0x10){if(srcFlags&0x10){for(auto x:v.normal)*dst++=x;}else{*dst++=0;*dst++=0;*dst++=bits(1);}}
    if(destFlags&0x40)*dst++=(srcFlags&0x40)?v.diffuse:0xffffffff;
    if(destFlags&0x80)*dst++=(srcFlags&0x80)?v.specular:0;
    unsigned srcN=(srcFlags&0xf00)>>8,dstN=(destFlags&0xf00)>>8;
    for(unsigned s=0;s<dstN;++s)for(unsigned j=0;j<sizeOfSet(destFlags,s);++j){
        unsigned si=s<srcN?s:srcN-1;
        *dst++=srcN?v.uv[si][j%sizeOfSet(srcFlags,si)]:0;
    }
}

extern "C" int jet2_mesh_convert_regression(){
#if __SIZEOF_POINTER__==4
    static_assert(sizeof(MeshDescription)==0x20,"ABI Xbox/PPC32 MeshDescription");
    static_assert(offsetof(MeshDescription,indices)==0x10,"ABI Xbox/PPC32 indices");
#endif
    // Tutte combinazioni dei set 0..4 e delle dimensioni 1..4 attraverso
    // ogni slot; stride sorgente con padding realmente deliberato.
    const DWORD guard=0xE5A5CAFE;
    unsigned cases=0;
    for(unsigned sn=0;sn<=4;++sn)for(unsigned dn=0;dn<=4;++dn)
    for(unsigned sv=0;sv<4;++sv)for(unsigned dv=0;dv<4;++dv)
    for(unsigned col=0;col<8;++col){
        DWORD sf=flagsOf(sn,sv,col&1,col&2,col&4);
        DWORD df=flagsOf(dn,dv,!(col&1),!(col&2),!(col&4));
        unsigned sw=words(sf),dw=words(df),stride=sw+2;
        DWORD src[3*26],dst[3*26],want[3*26];
        for(auto& x:src)x=guard;
        for(auto& x:dst)x=guard;
        for(auto& x:want)x=guard;
        for(unsigned v=0;v<3;++v){Vertex a=makeVertex(v);emit(src+v*stride,a,sf);expected(want+v*dw,a,sf,df);}
        MeshDescription mesh{reinterpret_cast<BYTE*>(src),3,sf,stride*4,nullptr,0,0,0};
        assert(ConvertMeshVertices(nullptr,dst,df,&mesh,0)==0);
        assert(memcmp(dst,want,sizeof(dst))==0);
        // Il padding sorveglia che la conversione non scriva nella sorgente.
        for(unsigned v=0;v<3;++v)assert(src[v*stride+sw]==guard && src[v*stride+sw+1]==guard);
        ++cases;
    }
    // Ultimo vertex tightly packed, diffuse + specular: il vecchio ramo
    // leggeva la word dopo specular (e quindi oltre la fine del buffer).
    DWORD srcLight[8]={bits(1),bits(2),bits(3),bits(0),bits(0),bits(1),0x88335577,0x11223344};
    DWORD dstLight[8]{};
    MeshDescription mesh{reinterpret_cast<BYTE*>(srcLight),1,0xD2,sizeof(srcLight),nullptr,0,0,0};
    lighting.calls=0;
    assert(ConvertMeshVertices(nullptr,dstLight,0xD2,&mesh,1)==0);
    assert(lighting.calls==1 && lighting.lastDiffuse==srcLight[6] && lighting.lastSpecular==srcLight[7]);
    assert(memcmp(srcLight,dstLight,sizeof(srcLight))==0);

    // FVF pesato nativo -> conversione formato desiderato -> skinning.
    // 0x1018: position, weight, packed bone word e normal.
    DWORD weighted[2][10]{};
    weighted[0][0]=bits(1);weighted[0][1]=bits(2);weighted[0][2]=bits(3);weighted[0][3]=bits(0.25f);weighted[0][4]=0xABCD0100;
    weighted[0][5]=bits(1);weighted[0][6]=bits(0);weighted[0][7]=bits(0);
    weighted[1][0]=bits(2);weighted[1][1]=bits(4);weighted[1][2]=bits(6);weighted[1][3]=bits(1);weighted[1][4]=0xDCBA0001;
    weighted[1][5]=bits(0);weighted[1][6]=bits(1);weighted[1][7]=bits(0);
    mesh={reinterpret_cast<BYTE*>(weighted),2,0x1018,sizeof(weighted[0]),nullptr,0,0,0};
    DWORD converted[2][8]{};
    assert(ConvertMeshVertices(nullptr,&converted[0][0],0x1018,&mesh,0)==0);
    assert(memcmp(weighted[0],converted[0],32)==0 && memcmp(weighted[1],converted[1],32)==0);
    alignas(16) float bones[2][16]={
        {1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},
        {2,0,0,0,0,2,0,0,0,0,2,0,8,4,2,1}};
    float skin[2][6]{};
    SkinVertices(&skin[0][0],reinterpret_cast<float*>(converted),&bones[0][0],2,32);
    near(skin[0][0],7.75f);near(skin[0][1],6.5f);near(skin[0][2],6.75f);
    near(skin[0][3],1.75f);near(skin[0][4],0);near(skin[0][5],0);
    near(skin[1][0],12);near(skin[1][1],12);near(skin[1][2],14);
    near(skin[1][3],0);near(skin[1][4],2);near(skin[1][5],0);
    // Outline conserva peso e packed bone, aggiunge width * normale,
    // scrive colore e rispetta stride anche nei vertici successivi.
    float outline[2][6]{};
    DWORD color=0xcc113355;
    assert(WriteOutlineVertices(nullptr,&outline[0][0],0x1048,&mesh,color,2)==0);
    near(outline[0][0],3);near(outline[0][1],2);near(outline[0][2],3);
    near(outline[1][0],2);near(outline[1][1],6);near(outline[1][2],6);
    assert(bits(outline[0][4])==weighted[0][4] && bits(outline[1][4])==weighted[1][4]);
    assert(bits(outline[0][5])==color && bits(outline[1][5])==color);
    // Input incompatibile: niente accessi e sentinel invariata.
    DWORD invalid[8];for(auto& x:invalid)x=guard;
    mesh.stride=4;assert(ConvertMeshVertices(nullptr,invalid,0x42,&mesh,0)!=0);
    mesh.stride=40;mesh.vertices=nullptr;assert(ConvertMeshVertices(nullptr,invalid,0x42,&mesh,0)!=0);
    mesh.vertices=reinterpret_cast<BYTE*>(weighted)+1;assert(ConvertMeshVertices(nullptr,invalid,0x42,&mesh,0)!=0);
    mesh.vertices=reinterpret_cast<BYTE*>(weighted);mesh.flags=2;
    assert(WriteOutlineVertices(nullptr,reinterpret_cast<float*>(invalid),0x42,&mesh,color,1)!=0);
    for(auto x:invalid)assert(x==guard);
    std::printf("MESH CONVERT PASS: %u FVF combinations, stride, skinning, outline, lighting inputs\n",cases);
    return 0;
}
#ifndef JET2_MESH_CONVERT_TEST_NO_MAIN
int main(){return jet2_mesh_convert_regression();}
#endif
