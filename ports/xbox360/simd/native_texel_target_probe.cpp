#include "../game_build/include/native_texel_le.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <initializer_list>

#if !defined(JET2_XBOX360_TARGET) || !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_BIG_ENDIAN__
#error "Questo gate deve eseguire il vero target big-endian Xbox 360"
#endif
static_assert(sizeof(void*)==4,"ABI Xbox 360 PPC32 richiesta");
#ifdef NDEBUG
#error "Non disattivare gli assert del gate"
#endif

int jet2_native_xgraphics_regression();

int main(){
    using namespace jet2::xbox360::texel;
    // Riferimento indipendente a byte letterali: la coppia store/load
    // potrebbe altrimenti passare anche se invertisse due volte il dato.
    uint8_t bytes[10];
    std::memset(bytes,0xa5,sizeof bytes);
    store16(bytes+1,0x1234);
    store24(bytes+3,0x12abcdef);
    store32(bytes+6,0x8899aabb);
    const uint8_t expected[]{0xa5,0x34,0x12,0xef,0xcd,0xab,0xbb,0xaa,0x99,0x88};
    assert(std::memcmp(bytes,expected,sizeof expected)==0);
    assert(load16(expected+1)==0x1234);
    assert(load32(expected+6)==0x8899aabb);
    uint8_t copied[6]={0xa5,0,0,0,0,0xa5};
    copy32(copied+1,expected+6);
    assert(copied[0]==0xa5&&copied[5]==0xa5&&std::memcmp(copied+1,expected+6,4)==0);

    // Non inferire il bpp dalla pitch. Verificare anche formato lined,
    // scrittura negativa di due righe e assenza di modifiche al padding.
    uint8_t rows[22];
    std::memset(rows,0xe7,sizeof rows);
    assert(pixel_bytes(0x12)==4&&pixel_bytes(0x11)==2&&pixel_bytes(0x13)==1);
    assert(pixel_bytes(0x0c)==0&&pixel_bytes(0xffffffff)==0);
    assert(fill_le(rows+11,2,2,-10,4,0x11223344));
    const uint8_t refRow[]{0x44,0x33,0x22,0x11,0x44,0x33,0x22,0x11};
    assert(std::memcmp(rows+1,refRow,8)==0&&std::memcmp(rows+11,refRow,8)==0);
    for(unsigned i:{0u,9u,10u,19u,20u,21u})assert(rows[i]==0xe7);
    uint8_t snapshot[sizeof rows];std::memcpy(snapshot,rows,sizeof rows);
    assert(!fill_le(rows,4,1,7,2,0)&&!fill_le(rows,1,2,INT32_MIN,1,0));
    assert(std::memcmp(rows,snapshot,sizeof rows)==0);
    assert(fill_le(rows+1,2,1,4,1,0x12345678));
    assert(rows[1]==0x78&&rows[2]==0x78&&rows[3]==snapshot[3]);
    std::puts("JET2_NATIVE_TEXEL_BYTES PASS");
    // Il secondo marker prova la vera implementazione staged XGCompressRect
    // e il decoder BC reale di Jet2, non una seconda funzione di prova.
    return jet2_native_xgraphics_regression();
}
