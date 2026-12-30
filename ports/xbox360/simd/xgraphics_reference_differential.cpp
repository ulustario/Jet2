#include "../game_build/include/native_xgraphics_abi.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
extern "C" HRESULT XGCompressRect(LPVOID,D3DFORMAT,DWORD,DWORD,DWORD,LPVOID,D3DFORMAT,DWORD,FLOAT,DWORD);
extern "C" HRESULT XGCompressRectReference(LPVOID,D3DFORMAT,DWORD,DWORD,DWORD,LPVOID,D3DFORMAT,DWORD,FLOAT,DWORD);
int main(){
    uint8_t src[256],a[64],b[64];uint32_t rand=71;
    for(unsigned trial=0;trial<256;trial++){
        for(auto&v:src){rand=rand*1664525u+1013904223u;v=uint8_t(rand>>24);}
        for(auto fmt:{D3DFMT_DXT1,D3DFMT_DXT2,D3DFMT_DXT4}){
            unsigned flags=fmt==D3DFMT_DXT1?0:trial&1;
            memset(a,0,sizeof a);memset(b,0,sizeof b);
            assert(XGCompressRect(a,fmt,0,8,8,src,D3DFMT_LIN_A8R8G8B8,0,0.25f,flags)==S_OK);
            assert(XGCompressRectReference(b,fmt,0,8,8,src,D3DFMT_LIN_A8R8G8B8,0,0.25f,flags)==S_OK);
            if(memcmp(a,b,fmt==D3DFMT_DXT1?32:64)){
                printf("mismatch trial %u format %x\n",trial,unsigned(fmt));return 1;
            }
        }
    }
    puts("S3 ORIGINAL DIFFERENTIAL PASS: 3072 blocks");
}
