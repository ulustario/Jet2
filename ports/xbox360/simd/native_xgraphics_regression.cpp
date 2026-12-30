#include "../../../host/skin.h"
#include "../game_build/include/native_xgraphics_abi.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

extern "C" HRESULT XGCompressRect(LPVOID,D3DFORMAT,DWORD,DWORD,DWORD,LPVOID,D3DFORMAT,DWORD,FLOAT,DWORD);

int jet2_native_xgraphics_regression(){
    using namespace jet2::xbox360::texel;
    // Unaligned storage e padding: colori numerici CPU diventano BGRA/LE.
    uint8_t rows[19];memset(rows,0xa5,sizeof rows);
    assert(fill_le(rows+1,3,2,8,2,0xf81f));
    for(unsigned y=0;y<2;y++){
        for(unsigned x=0;x<3;x++)assert(load16(rows+1+y*8+x*2)==0xf81f);
        assert(rows[1+y*8+6]==0xa5&&rows[1+y*8+7]==0xa5);
    }
    assert(rows[0]==0xa5&&rows[18]==0xa5);
    uint8_t srcRaw[65],dstRaw[18];auto* src=srcRaw+1;auto* dst=dstRaw+1;
    uint32_t decoded[16];
    for(D3DFORMAT format:{D3DFMT_DXT1,D3DFMT_DXT2,D3DFMT_DXT4}){
        const unsigned blockBytes=format==D3DFMT_DXT1?8:16;
        for(uint32_t color:{0xffff0000u,0xff0000ffu,0xffffffffu}){
            for(unsigned n=0;n<16;n++)store32(src+4*n,color);
            memset(dstRaw,0xa5,sizeof dstRaw);
            assert(XGCompressRect(dst,format,0,4,4,src,D3DFMT_LIN_A8R8G8B8,0,0.0f,0)==S_OK);
            skin::DecodeBlock(format,dst,decoded);
            for(unsigned n=0;n<16;n++){
                for(unsigned c=0;c<4;c++)
                    assert(std::abs(int(decoded[n]>>(8*c)&255)-int(color>>(8*c)&255))<=8);
            }
            assert(dstRaw[0]==0xa5&&dstRaw[blockBytes+1]==0xa5);
        }
    }
    for(unsigned n=0;n<16;n++)store32(src+4*n,n&1?0xffff0000u:0x0000ff00u);
    assert(XGCompressRect(dst,D3DFMT_DXT1,0,4,4,src,D3DFMT_LIN_A8R8G8B8,0,0.0f,0)==S_OK);
    skin::DecodeBlock(D3DFMT_DXT1,dst,decoded);
    for(unsigned n=0;n<16;n++)assert((decoded[n]>>24)==(n&1?255u:0u));
    for(unsigned n=0;n<16;n++)store32(src+4*n,(n*17u<<24)|0x00ff0000u);
    for(D3DFORMAT format:{D3DFMT_DXT2,D3DFMT_DXT4}){
        assert(XGCompressRect(dst,format,0,4,4,src,D3DFMT_LIN_A8R8G8B8,0,0.0f,0)==S_OK);
        skin::DecodeBlock(format,dst,decoded);
        for(unsigned n=0;n<16;n++)assert(std::abs(int(decoded[n]>>24)-int(n*17))<= (format==D3DFMT_DXT2?8:40));
    }
    memset(src,0,64);
    assert(XGCompressRect(dst,D3DFMT_DXT4,0,4,4,src,D3DFMT_LIN_A8R8G8B8,0,0.0f,0)==S_OK);
    skin::DecodeBlock(D3DFMT_DXT4,dst,decoded);
    for(auto color:decoded)assert((color>>24)==0);
    // Mip 1x2: il codec originale va mantenuto, ma il bordo non si legge.
    uint8_t tiny[8];store32(tiny,0xff00ff00);store32(tiny+4,0xff00ff00);
    memset(dstRaw,0xa5,sizeof dstRaw);
    assert(XGCompressRect(dst,D3DFMT_DXT2,0,1,2,tiny,D3DFMT_LIN_A8R8G8B8,0,0.0f,0)==S_OK);
    skin::DecodeBlock(D3DFMT_DXT2,dst,decoded);
    assert((decoded[0]&0xff00ff00u)==0xff00ff00u&&(decoded[4]&0xff00ff00u)==0xff00ff00u);
    assert(dstRaw[0]==0xa5&&dstRaw[17]==0xa5);
    // Source RGB565 LE e pitch padded. Non toccare il padding di destinazione.
    uint8_t rgb565[32];for(unsigned n=0;n<16;n++)store16(rgb565+2*n,0xf800);
    assert(XGCompressRect(dst,D3DFMT_DXT1,0,4,4,rgb565,D3DFMT_LIN_R5G6B5,0,0.0f,0)==S_OK);
    skin::DecodeBlock(D3DFMT_DXT1,dst,decoded);assert((decoded[0]&0xffff0000u)==0xffff0000u);
    uint8_t wideSrc[320],wideDst[80];memset(wideSrc,0,sizeof wideSrc);memset(wideDst,0xa5,sizeof wideDst);
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)store32(wideSrc+y*40+x*4,0xff123456);
    assert(XGCompressRect(wideDst,D3DFMT_DXT2,40,8,8,wideSrc,D3DFMT_LIN_A8R8G8B8,40,0.0f,0)==S_OK);
    for(unsigned y=0;y<2;y++)for(unsigned x=32;x<40;x++)assert(wideDst[y*40+x]==0xa5);
    assert(XGCompressRect(dst,D3DFMT_DXT2,0,0,4,src,D3DFMT_LIN_A8R8G8B8,0,0.0f,0)==E_INVALIDARG);
    assert(XGCompressRect(dst,D3DFMT_DXT2,0,4,4,src,D3DFMT_LIN_A8R8G8B8,0,0.0f,2)==E_INVALIDARG);
    assert(XGCompressRect(dst,D3DFMT_DXT2,0,4,4,src,D3DFMT_LIN_A8R8G8B8,1,0.0f,0)==E_INVALIDARG);
    std::puts("JET2_NATIVE_XGRAPHICS PASS");
    return 0;
}
#ifndef JET2_NATIVE_XGRAPHICS_TEST_NO_MAIN
int main(){return jet2_native_xgraphics_regression();}
#endif
