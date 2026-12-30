// Esegue le due unità C++ reali di Jet2, linkate separatamente.
// Non include né ricopia il codice delle unità.
#include <xtl.h>
#include "MMatrix.hpp"
#include "MMath.hpp"
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstring>

static float storage[16*5];
static float* top=storage+16;
float* g_lpMatrixStackBase=storage;
float** g_lplpCurrentMatrix=&top;
static float lookAt[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
float* g_lpMMatrixLookAt=lookAt;
float g_MMatrixScratchVectors[2][4]{};
extern const float g_fThrees[]={3.3333f,0.3f};
static D3DVECTOR4 ones{1,1,1,1};
D3DVECTOR4* g_lpMMatrix1Vector=&ones;
static MGLSINCOS angle_table[4096]{};
MGLSINCOS* s_lpSinCosTable=angle_table;

static void near(float actual,float expected,float eps=0.00005f) {
    assert(fabsf(actual-expected)<=eps*(1+fabsf(expected)));
}
static void check(const float* actual,const float* expected,int count,float eps=0.00005f) {
    for(int i=0;i<count;++i) near(actual[i],expected[i],eps);
}
static void product(const float* a,const float* b,float* c) {
    for(int row=0;row<4;++row) for(int col=0;col<4;++col){
        double sum=0;
        for(int k=0;k<4;++k) sum+=double(a[4*row+k])*b[4*k+col];
        c[4*row+col]=float(sum);
    }
}
static const float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};

extern "C" int jet2_matrix_regression(){
    top=storage+16;
    angle_table[0]={0,1}; angle_table[1024]={1,0}; angle_table[2048]={0,-1}; angle_table[3072]={-1,0};
    IdentityMatrix(); check(top,identity,16);
    Translate(4,5,6);
    float v[3]={1,2,3},result[4]={0,0,0,449};
    const float translated[3]={5,7,9}, translation[3]={4,5,6};
    TransformVertex(result,v); check(result,translated,3); assert(result[3]==449);
    TransformVertex(result,nullptr);check(result,translation,3);
    TransformNormal(result,v);check(result,v,3);
    PushMatrix(); assert(top==storage+32);
    check(top+12,translation,3); Scale(2,3,4);
    float normal[3]={2,6,12};
    TransformNormal(result,v); check(result,normal,3);
    // Le versioni in-place devono salvare tutti gli elementi d'ingresso.
    float alias[3]={1,2,3};TransformNormal(alias,alias);check(alias,normal,3);
    PopMatrix(); assert(top==storage+16);check(top+12,translation,3);
    PushIdentityMatrix(); check(top,identity,16);PopMatrix();
    // Ingresso/uscita con stride diversi; quattro float di output, nessun overrun.
    float src[2][5]={{1,2,3,501,502},{-1,0,1,503,504}};
    float dst[2][6]={{0,0,0,0,601,602},{0,0,0,0,603,604}};
    MGLTRANSFORMVERTICES request{&dst[0][0],&src[0][0],
        reinterpret_cast<float*>(sizeof(dst[0])),reinterpret_cast<float*>(sizeof(src[0]))};
    TransformVertices(&request,2);
    const float a0[4]={5,7,9,1},a1[4]={3,5,7,1};
    check(dst[0],a0,4);check(dst[1],a1,4);
    assert(dst[0][4]==601 && dst[0][5]==602 && dst[1][4]==603 && dst[1][5]==604);

    float a[16]={2,0.25f,0.5f,0, 0.125f,3,0.75f,0, 0.5f,0.25f,4,0, 1,2,3,1};
    float b[16]={1,2,0.5f,0, 0,1,2,0, 2,1,1,0, -3,4,5,1};
    float expected[16],actual[16];
    product(b,a,expected);LoadMatrix(a);MultiMatrix(b);StoreMatrix(actual);check(actual,expected,16);
    product(a,b,expected);LoadMatrix(a);MultiMatrixReverse(b);StoreMatrix(actual);check(actual,expected,16);
    LoadMatrix(a);TransposeMatrix();StoreMatrix(actual);
    for(int r=0;r<4;++r)for(int c=0;c<4;++c)near(actual[4*r+c],a[4*c+r]);
    TransposeMatrix();StoreMatrix(actual);check(actual,a,16);
    LoadMatrix(a);InverseMatrix();StoreMatrix(actual);
    product(a,actual,expected);check(expected,identity,16,0.0002f);
    product(actual,a,expected);check(expected,identity,16,0.0002f);

    // Rotazioni a 90 gradi esatte tramite tabella. Matrici row-major,
    // quaternion con convenzione opposta alla RotateZ per identico z positivo.
    IdentityMatrix();RotateZ(0x4000);
    float ex[3]={1,0,0},ey[3]={0,1,0},ez[3]={0,0,1},minusY[3]={0,-1,0};
    TransformNormal(result,ex);check(result,ey,3);
    IdentityMatrix();RotateX(0x4000);TransformNormal(result,ey);check(result,ez,3);
    IdentityMatrix();RotateY(0x4000);TransformNormal(result,ez);check(result,ex,3);
    IdentityMatrix(); MGLQUATERNION q{sqrtf(0.5f),0,0,sqrtf(0.5f)};
    RotateQuaternion(&q);TransformNormal(result,ex);check(result,minusY,3);
    IdentityMatrix();q={1,0,0,0};RotateQuaternion(&q);check(top,identity,16);
    ScaleX(2);ScaleY(3);ScaleZ(4);TransformNormal(result,v);check(result,normal,3);
    std::puts("SIMD MATRIX PASS: actual MatrixStack and MatrixQuaternions, stacks, strides, products, inverse, rotations");
    return 0;
}
#ifndef JET2_MATRIX_TEST_NO_MAIN
int main(){return jet2_matrix_regression();}
#endif
