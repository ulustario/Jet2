// Tutti i simboli matematici e i globali provengono dalle unità vere.
#include <xtl.h>
#include "MMatrix.hpp"
#include "MMath.hpp"
#include "CollisionPlane.hpp"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>

bool jet2_math_fail_alloc=false;
extern BOOL __fastcall SpheresOverlap(float*,float*,float*);
extern int __cdecl DegreesToAngle(float);
extern void __fastcall RotateVectorY(float*,float*,int);
extern float __cdecl Hypot(float,float);

static void near(float v,float expected,float eps=0.00005f) {
    assert(fabsf(v-expected)<=eps*(1+fabsf(expected)));
}
static void vector(const D3DVECTOR& v,float x,float y,float z) {
    near(v.x,x);near(v.y,y);near(v.z,z);
}
static uint32_t bits(float v) { uint32_t u; memcpy(&u,&v,4); return u; }

extern "C" int jet2_mmath_regression(){
    // ABI locale: la versione di libreria non è un formato disco.
    static_assert(sizeof(SMVersion)==4);
    static_assert(sizeof(CollisionPlane)==0x20 && sizeof(SegmentRecord)==0x30);
    static_assert(sizeof(TrianglePlane)==0x30);
    SMVersion version{};version.m_dwVersion=0x200;
    assert(version.m_wVersionMinor==0 && version.m_cVersionMajor==2 && version.unused==0);
    version.m_wVersionMinor=0x1234;version.m_cVersionMajor=0x56;
    assert(version.m_dwVersion==0x12345600);
    // Le allocazioni sono testate anche in fallimento.
    jet2_math_fail_alloc=true;assert(MMath_Initialize()==E_OUTOFMEMORY);
    assert(MMatrix_Initialize(6)==E_OUTOFMEMORY);
    jet2_math_fail_alloc=false;
    assert(MMath_Initialize()==0);assert(s_lpSinCosTable);
    assert(MMatrix_Initialize(6)==0);assert(GetCurrentMatrixPointer());

    // Export-import veri dei due moduli (controllano proprio SMVersion).
    auto* mathLib=reinterpret_cast<SMMathExport*>(MMath_ExportLibrary());
    assert(mathLib->version.m_dwVersion==0x200 && MMath_ImportLibrary(mathLib)==0);
    auto* matrixLib=reinterpret_cast<SMMatrixExport*>(MMatrix_ExportLibrary());
    assert(matrixLib->m_Version.m_dwVersion==0x200 && MMatrix_ImportLibrary(matrixLib)==0);

    // Distanza usata da GraphSearch, CRobo, CBenz, CPointWalker e audio 3D.
    // Verifica contro riferimento indipendente anche con segni e frazioni.
    for(int i=-12;i<=12;++i){
        D3DVECTOR a{1.25f*i,0.5f*i-3,2.25f-i},b{1.5f,3.0f*i,-4.75f};
        double x=double(a.x)-b.x,y=double(a.y)-b.y,z=double(a.z)-b.z;
        float expected=float(x*x+y*y+z*z);
        near(vDistSquared(&a,&b),expected);near(g_floatResults[0],expected);
        near(vDistSquared(&b,&a),expected);
        near(vDist(&a,&b),sqrtf(expected));
    }
    D3DVECTOR a{3,4,0},b{0,2,1},out{};
    near(vNorm(&a),5);near(vNormSquared(&a),25); near(vDot(&a,&b),8);
    near(vNormalizedEx(&out,&a),5);vector(out,0.6f,0.8f,0);
    vVecProd(&out,&a,&b);vector(out,4,-3,6);
    vVecProd(&a,&a,&b);vector(a,4,-3,6);
    vLerp(&out,&a,&b,0.5f);vector(out,2,-0.5f,3.5f);
    vNegate(&out,&out);vector(out,-2,0.5f,-3.5f);
    D3DVECTOR signedZero{0.0f,-0.0f,1};vNegate(&signedZero,&signedZero);
    assert(bits(signedZero.x)==0x80000000 && bits(signedZero.y)==0 && signedZero.z==-1);
    near(Hypot(3,4),5);near(FSat(10,0,1),1);near(FSat(-2,0,1),0);
    assert(DegreesToAngle(90)==16384);
    // FISTP x87: dominio valido conserva l'unità angolare a 16 bit;
    // un risultato non rappresentabile deve essere indefinite 0x80000000,
    // non un cast C++ indefinito. Il risultato scratch conserva gli stessi bit.
    assert(ASin(0)==0&&ASin(1)==0x4000&&ASin(-1)==-0x4000);
    assert(ACos(1)==0&&ACos(0)==0x4000&&ACos(-1)==0x8000);
    assert(ATan(1,0)==0x4000&&ATan(-1,0)==-0x4000&&ATan(0,1)==0);
    assert(ASin(2.0f)==INT32_MIN&&bits(g_floatResults[0])==0x80000000);
    assert(ACos(-2.0f)==INT32_MIN&&bits(g_floatResults[0])==0x80000000);
    assert(ATan(NAN,0.0f)==INT32_MIN&&bits(g_floatResults[0])==0x80000000);
    near(Sin(0x4000),1);near(Cos(0x4000),0);near(Sin(-0x4000),-1);
    float v[3]={1,2,0},rot[3];RotateVectorY(rot,v,0x4000);near(rot[0],0);near(rot[1],2);near(rot[2],-1);
    IdentityMatrix();Translate(5,6,7);RotateY(0x4000);
    TransformVertex(rot,v);near(rot[0],5);near(rot[1],8);near(rot[2],6);
    // RNG originale e scratch conversione: overflow del generatore unsigned
    // definito, non un nuovo generatore per la piattaforma.
    uint32_t state=0xdeadbeef;SeedRandom(state);
    for(int i=0;i<32;++i){state=state*0x55+0x7f;assert(Random()==(state&0x7fff));}
    state=state*0x55+0x7f;near(FRandom(),float(state&0xffff)/65535.0f);
    assert(bits(g_floatResults[0])==(state&0xffff));

    // Collisioni: strutture e simboli veri, niente sostituzione del motore.
    float sa[4]={0,0,0,1},sb[4]={2,0,0,1},distance=-1;
    assert(SpheresOverlap(&distance,sa,sb));near(distance,4);
    sb[0]=2.125f;assert(!SpheresOverlap(&distance,sa,sb));near(distance,sb[0]*sb[0]);
    float start[3]={0,0,0},end[3]={2,0,0},point[3]={1,3,0},nearest[3];
    SegmentRecord segment;MakeSegment(reinterpret_cast<float*>(&segment),start,end);
    vector(segment.direction,1,0,0);
    float mid[3]={1,0,0},beyond[3]={3,0,0};
    assert(IsPointBetween(reinterpret_cast<float*>(&segment),mid));
    assert(!IsPointBetween(reinterpret_cast<float*>(&segment),beyond));
    PlaneLine line;MakeLine(reinterpret_cast<float*>(&line),start,end);
    near(DistanceToLine(nearest,point,reinterpret_cast<float*>(&line)),3);
    near(nearest[0],1);near(nearest[1],0);near(nearest[2],0);
    float c1[3]={2,0,0},c2[3]={0,2,0};
    TrianglePlane triangle;MakeTriangle(reinterpret_cast<float*>(&triangle),start,c1,c2);
    vector(triangle.normal,0,0,1);
    float inside[3]={0.5f,0.5f,0},outside[3]={2,2,0};
    assert(IsInTriangle(reinterpret_cast<float*>(&triangle),inside));
    assert(!IsInTriangle(reinterpret_cast<float*>(&triangle),outside));
    float off[3]={1,1,5};
    near(DistanceToPlane(nearest,off,reinterpret_cast<float*>(&triangle)),5);
    near(nearest[0],1);near(nearest[1],1);near(nearest[2],0);
    float verticalStart[3]={1,1,5},verticalEnd[3]={1,1,0};
    MakeLine(reinterpret_cast<float*>(&line),verticalStart,verticalEnd);
    assert(IntersectLinePlane(nearest,reinterpret_cast<float*>(&line),reinterpret_cast<float*>(&triangle)));
    near(nearest[0],1);near(nearest[1],1);near(nearest[2],0);

    MMatrix_Uninitialize();UninitializeSinCos();assert(!s_lpSinCosTable);
    std::puts("MUSASHI MATH PASS: actual MMath/MMatrix/CollisionPlane, ABI versions, RNG, graph distances, transformations and collision");
    return 0;
}
#ifndef JET2_MMATH_TEST_NO_MAIN
int main(){return jet2_mmath_regression();}
#endif
