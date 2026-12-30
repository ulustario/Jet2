#include "cri.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern Sint32 ADX_DecodeInfo(Uint8*,Sint32,Sint16*,Sint8*,Sint8*,Sint8*,Sint8*,Uint32*,Uint32*,Sint32*);
extern Sint32 ADX_ScanInfoCode(Uint8*,Sint32,Sint16*);
extern Sint32 ADX_DecodeInfoExLoop(Uint8*,Sint32,Sint32*,Sint16*,Sint16*,Sint32*,Sint32*,Sint32*,Sint32*);
extern Sint32 ADX_DecodeFooter(Uint8*,Sint32,Sint16*);
extern Sint32 ADX_DecodeMono3(Uint8*,Sint32,Sint16*,Sint16*,Sint16,Sint16);
// Debug marker for the actual XEX runner; host test remains standalone.
#ifdef JET2_XBOX360_TARGET
#include <stdbool.h>
extern bool xsdk_log_set_dbgprint(bool);
extern void xsdk_log_write(const char*,...);
#endif
int main(void) {
#ifdef JET2_XBOX360_TARGET
    xsdk_log_set_dbgprint(true);
#endif
    Uint8 raw[65]={0}, *b=raw+1; // header volutamente disallineato
    b[0]=0x80; b[2]=0; b[3]=0x30; b[4]=3; b[5]=18; b[6]=4; b[7]=2;
    b[9]=0; b[10]=0xbb; b[11]=0x80; b[13]=1; b[14]=0x77;
    b[0x16+1]=1; b[0x1a+1]=1;
    b[0x1c+3]=0x12; b[0x20+2]=0x34; b[0x24+1]=0x56; b[0x28]=1;
    Sint16 off=0, loops=0, type=0;
    Sint8 fmt=0,bps=0,size=0,nch=0;
    Uint32 rate=0,samples=0;
    Sint32 block=0,ins=0,start=0,startoff=0,end=0,endoff=0;
    assert(ADX_ScanInfoCode(b,64,&off)==0 && off==0);
    assert(ADX_DecodeInfo(b,64,&off,&fmt,&bps,&size,&nch,&rate,&samples,&block)==0);
    assert(off==52 && fmt==3 && bps==4 && size==18 && nch==2 && rate==48000 && samples==0x17700 && block==32);
    assert(ADX_DecodeInfoExLoop(b,64,&ins,&loops,&type,&start,&startoff,&end,&endoff)==0);
    assert(loops==1 && type==1 && start==0x12 && startoff==0x3400 && end==0x560000 && endoff==0x01000000);
    b[1]=1; assert(ADX_DecodeFooter(b,16,&off)==0 && off==52);
    memset(b,0,64); b[0]=1; b[1]=2; b[2]=0x1f;
    Sint16 pcm[32]={0}, hist[2]={0};
    assert(ADX_DecodeMono3(b,1,pcm,hist,0,0)==1);
    assert(pcm[0]==259 && pcm[1]==-259 && pcm[2]==0);
    memset(b,0,64); b[0]=0x80;
    assert(ADX_DecodeMono3(b,1,pcm,hist,0,0)==0);
#ifdef JET2_XBOX360_TARGET
    xsdk_log_write("JET2_ADX_CODEC_SYNTHETIC_PASS");
#else
    puts("JET2_ADX_CODEC_SYNTHETIC_PASS");
#endif
    return 0;
}
