// Tutti gli algoritmi SIMD derivano dalle unità reali Jet2.
#include "MeshCpuFixture.hpp"
#include "MMath.hpp"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>

void* g_currentMatrixSlot=nullptr; // collegati alle librerie vere in setup
void* g_sinCosTable=nullptr;
extern bool jet2_math_fail_alloc; // fornito da mmath_regression
extern void __fastcall UnpackColour(D3DVECTOR4*,UINT);
extern void __fastcall UnpackColourRGB(D3DVECTOR*,UINT);
extern void __fastcall ElementMulAdd(float*,float*,float*,float*);
extern void __fastcall TriangleNormal(D3DVECTOR*,const D3DVECTOR*,const D3DVECTOR*,const D3DVECTOR*);
extern float __cdecl ReciprocalEstimate(float);

static void near(float v,float expected){assert(fabsf(v-expected)<0.00005f*(1+fabsf(expected)));}
static void same(const float* v,const float* expected,int n){for(int i=0;i<n;++i)near(v[i],expected[i]);}
static uint32_t word(const float* p){uint32_t v;memcpy(&v,p,4);return v;}
static void word(float* p,uint32_t v){memcpy(p,&v,4);}
static float mat(const float* v,const float* m,int c,bool point){
    double x=point?m[12+c]:0;
    for(int k=0;k<3;++k)x+=double(v[k])*m[k*4+c];
    return float(x);
}

extern "C" int jet2_mesh_math_regression(){
    jet2_math_fail_alloc=false;
    assert(MMath_Initialize()==0);assert(MMatrix_Initialize(6)==0);
    g_currentMatrixSlot=reinterpret_cast<SMMatrixExport*>(MMatrix_ExportLibrary())->m_lplpCurrentMatrix;
    g_sinCosTable=s_lpSinCosTable;

    // Copie di bit e stride realmente eseguite da MeshLists.
    alignas(16) float srcRows[3][8]{},dstRows[3][4]{};
    for(int i=0;i<3;++i)for(int j=0;j<4;++j)word(&srcRows[i][j],0x7fc00000+i*4+j);
    CopyRows(dstRows,srcRows,3,32);
    for(int i=0;i<3;++i)assert(memcmp(srcRows[i],dstRows[i],16)==0);

    // Doppio osso: indici sono un DWORD numerico nativo dopo il loader LE,
    // non i due primi byte in memoria su PPC. Peso e normali nativi.
    alignas(16) float bones[2][16]={
        {1,0,0,0,0,1,0,0,0,0,1,0,1,2,3,1},
        {2,0,0,0,0,3,0,0,0,0,4,0,10,20,30,1}
    };
    float input[3][8]={{1,2,3,0.25f,0,1,2,3},{-2,1,4,0,0,2,1,3},{1,-2,3,1,0,0,1,0}};
    word(&input[0][4],0xAABB0100);word(&input[1][4],0xAABB0001);word(&input[2][4],0xAABB0100);
    struct SkinResult {float vertices[3][6]; uint32_t sentinel;};
    SkinResult skin{};skin.sentinel=0xCAFEBABE;
    SkinVertices(&skin.vertices[0][0],&input[0][0],&bones[0][0],3,sizeof(input[0]));
    for(int i=0;i<3;++i){
        unsigned index=word(&input[i][4]); unsigned a=index&255,b=(index>>8)&255;
        float w=input[i][3];
        for(int c=0;c<3;++c){
            near(skin.vertices[i][c],mat(input[i],bones[a],c,true)*w+mat(input[i],bones[b],c,true)*(1-w));
            near(skin.vertices[i][3+c],mat(&input[i][5],bones[a],c,false)*w+mat(&input[i][5],bones[b],c,false)*(1-w));
        }
    }
    assert(skin.sentinel==0xCAFEBABE);
    struct PosResult {float p[3][3];uint32_t sentinel;};PosResult pos{};
    float weighted[3][5]{};
    for(int i=0;i<3;++i)memcpy(weighted[i],input[i],20);
    pos.sentinel=0x1234FACE;SkinPositions(&pos.p[0][0],&weighted[0][0],&bones[0][0],3,20);
    for(int i=0;i<3;++i)same(pos.p[i],skin.vertices[i],3);
    assert(pos.sentinel==0x1234FACE);
    float rigid[2][7]={{1,2,3,0,1,2,3},{2,3,4,0,0,1,0}}, rigidResult[2][6]{};
    word(&rigid[0][3],1);word(&rigid[1][3],0);
    TransformVerticesByBone(&rigidResult[0][0],&rigid[0][0],&bones[0][0],2,28);
    for(int i=0;i<2;++i)for(int c=0;c<3;++c){
        near(rigidResult[i][c],mat(rigid[i],bones[1-i],c,true));
        near(rigidResult[i][3+c],mat(&rigid[i][4],bones[1-i],c,false));
    }
    float rigidPos[2][4]{},rigidOut[2][3]{};
    for(int i=0;i<2;++i)memcpy(rigidPos[i],rigid[i],16);
    TransformPositionsByBone(&rigidOut[0][0],&rigidPos[0][0],&bones[0][0],2,16);
    for(int i=0;i<2;++i)same(rigidOut[i],rigidResult[i],3);

    float a[2][8]={{0,2,4,123,1,0,0,124},{2,4,6,125,0,1,0,126}};
    float b[2][8]={{4,6,8,223,0,1,0,224},{6,8,10,225,0,0,1,226}};
    float interp[2][8]={{0,0,0,777,0,0,0,778},{0,0,0,779,0,0,0,780}};
    InterpolateVertices(&interp[0][0],&a[0][0],&b[0][0],2,32,0.5f,16);
    const float h=sqrtf(0.5f);
    const float want[2][8]={{2,4,6,777,h,h,0,778},{4,6,8,779,0,h,h,780}};
    same(interp[0],want[0],8);same(interp[1],want[1],8);
    InterpolatePositions(&interp[0][0],&a[0][0],&b[0][0],2,32,1);
    same(interp[0],b[0],3);same(interp[1],b[1],3);

    // Quattro vertici e word colore/UV reali. Usa lo stack matrici reale.
    IdentityMatrix();Translate(10,20,30);
    float quad[4][6]={{0,0,0,0,0,0},{1,0,0,0,0,0},{1,1,0,0,0,0},{0,1,0,0,0,0}};
    for(int i=0;i<4;++i){word(&quad[i][3],0xABCDEF00+i);word(&quad[i][4],0x13572400+i);}
    QuadDesc desc{1,2,3,0x4000,0xAA123456,0,2,3};
    alignas(16) float out[4][6]{};
    BuildQuadVertices(reinterpret_cast<DWORD*>(out),&desc,reinterpret_cast<const BYTE*>(quad));
    const float wantQuad[4][3]={{11,22,33},{11,24,33},{8,24,33},{8,22,33}};
    for(int i=0;i<4;++i){
        same(out[i],wantQuad[i],3);
        assert(word(&out[i][3])==desc.color && word(&out[i][4])==word(&quad[i][3]) && word(&out[i][5])==word(&quad[i][4]));
    }
    alignas(16) float center[4]={3,4,5,1},table[8]={10,20,30,40,50,60,70,80},line[12]{};
    WriteWidePointX(line,center,1,table,2);
    const float wantWide[12]={2,4,5,1,50,60,4,4,5,1,70,80};
    same(line,wantWide,12);

    // Helper della pipeline dei vertici, con colori packed e scratch MMath vere.
    D3DVECTOR4 colour{};UnpackColour(&colour,0x80402010);
    near(colour.x,64/255.0f);near(colour.y,32/255.0f);near(colour.z,16/255.0f);near(colour.w,128/255.0f);
    D3DVECTOR normal{},p0{0,0,0},p1{2,0,0},p2{0,3,0};
    TriangleNormal(&normal,&p0,&p1,&p2);near(normal.x,0);near(normal.y,0);near(normal.z,1);
    float x[3]={1,2,3},y[3]={3,4,5},z[3]={10,20,30};ElementMulAdd(x,x,y,z);
    const float wantMul[3]={13,28,45};same(x,wantMul,3);
    near(ReciprocalEstimate(4),0.25f);near(g_floatResults[0],0.25f);

    g_currentMatrixSlot=nullptr;g_sinCosTable=nullptr;
    MMatrix_Uninitialize();UninitializeSinCos();
    std::puts("MESH MATH PASS: actual MeshLists/SseHelpers, skinned vertices, packed bone/colour words, quad and interpolation");
    return 0;
}
#ifndef JET2_MESH_TEST_NO_MAIN
int main(){return jet2_mesh_math_regression();}
#endif
