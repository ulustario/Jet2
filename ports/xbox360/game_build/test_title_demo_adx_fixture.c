/* Verifica codec REALE sul file ADX diagnostico della fixture titolo. */
#include "cri.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern Sint32 ADX_DecodeInfo(Uint8*,Sint32,Sint16*,Sint8*,Sint8*,Sint8*,Sint8*,Uint32*,Uint32*,Sint32*);
extern Sint32 ADX_ScanInfoCode(Uint8*,Sint32,Sint16*);
extern Sint32 ADX_DecodeFooter(Uint8*,Sint32,Sint16*);
extern Sint32 ADX_DecodeMono3(Uint8*,Sint32,Sint16*,Sint16*,Sint16,Sint16);
extern void ADX_GetCoefficient(Sint32,Sint32,Sint16*,Sint16*);
#ifndef JET2_ADX_SILENCE_SAMPLES
#define JET2_ADX_SILENCE_SAMPLES 480000
#endif
int main(int argc,char** argv){
    assert(argc==2);FILE* f=fopen(argv[1],"rb");assert(f);
    /* Allineamento naturale per il sorgente originale Xbox LE, il target
       utilizza la versione endian-safe dello stesso decoder. */
    union { Uint16 align;Uint8 bytes[52]; } header;
    assert(fread(header.bytes,1,sizeof header.bytes,f)==sizeof header.bytes);
    Sint16 off=0;
    Sint8 fmt=0,bps=0,size=0,nch=0;
    Uint32 rate=0,samples=0;
    Sint32 block=0;
    assert(ADX_ScanInfoCode(header.bytes,52,&off)==0&&off==0);
    assert(ADX_DecodeInfo(header.bytes,52,&off,&fmt,&bps,&size,&nch,&rate,&samples,&block)==0);
    assert(off==52&&fmt==3&&bps==4&&size==18&&nch==2&&rate==48000&&samples==JET2_ADX_SILENCE_SAMPLES&&block==32);
    assert(samples>=0x2000&&samples%32==0&&header.bytes[18]==3&&
           !memcmp(header.bytes+46,"(c)CRI",6));
    /* ADX v3 finite, nessun metadata di loop nel file diagnostico. */
    for(unsigned j=20;j<46;++j)assert(header.bytes[j]==0);
    Sint16 c1=0,c2=0,hist[2][2]={{0,0},{0,0}},pcm[32];
    ADX_GetCoefficient(500,rate,&c1,&c2);
    union {Uint16 align;Uint8 bytes[18];} frame;
    for(Uint32 i=0;i<samples/32;++i)for(unsigned ch=0;ch<2;++ch){
        assert(fread(frame.bytes,1,18,f)==18);
        for(unsigned j=0;j<18;++j)assert(frame.bytes[j]==0);
        assert(ADX_DecodeMono3(frame.bytes,1,pcm,hist[ch],c1,c2)==1);
        for(unsigned j=0;j<32;++j)assert(pcm[j]==0);
    }
    assert(fread(frame.bytes,1,18,f)==18&&ADX_DecodeFooter(frame.bytes,18,&off)==0&&off==18);
    assert(ADX_DecodeMono3(frame.bytes,1,pcm,hist[0],c1,c2)==0);
    assert(fgetc(f)==EOF&&!ferror(f));fclose(f);
    printf("JET2_TITLE_DEMO_ADX_FIXTURE_HOST PASS: actual ADX decode %u x2 silent samples, 48k stereo, EOF\n",(unsigned)samples);
}
