#!/usr/bin/env python3
"""Regressione server ADXSTM originale staged, senza ADX/audio/asset.
Mock solo CVFS/Joints: verifica la macchina a stati reale su EOF fisico e loop.
"""
import argparse
from pathlib import Path
import tempfile
import subprocess
import os
from audio_prepare import transform

def body(src,signature):
    start=src.index(signature+"\n{")
    pos=src.index("{",start)
    depth=1
    end=pos+1
    while depth:
        if src[end]=="{":depth+=1
        elif src[end]=="}":depth-=1
        end+=1
    return src[start:end]

def materialize(src):
    t=transform("adx_stmc.c",src.read_text(encoding="latin1"))
    st=t.index("typedef struct {")
    end=t.index("} ADX_STM;",st)+len("} ADX_STM;")
    return """
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <assert.h>
typedef int32_t Sint32;
typedef int8_t Sint8;
typedef struct { Sint8 *data; Sint32 len; } SJCK;
typedef struct SJOBJ *SJ;
typedef struct {
    Sint32 (*GetNumData)(SJ,Sint32);
    void (*GetChunk)(SJ,Sint32,Sint32,SJCK*);
    void (*PutChunk)(SJ,Sint32,SJCK*);
    void (*UngetChunk)(SJ,Sint32,SJCK*);
} SJVT;
struct SJOBJ { SJVT *vtbl; };
"""+t[st:end]+"""
static unsigned char chunk[65536];
static Sint32 tell,requested,submitted,reqCalls;
Sint32 adxstmf_num_rtry,adxstm_sj_internal_error_cnt;
static Sint32 ADXSTM_Tell(ADX_STM *s) {(void)s;return tell;}
static Sint32 cvFsGetStat(void *fh) {(void)fh;return 1;}
static Sint32 cvFsReqRd(void *fh,Sint32 n,Sint8 *buf) {
    (void)fh;(void)buf;assert(n>0);requested=n;++reqCalls;return n;
}
static void SJ_SplitChunk(SJCK* src,Sint32 n,SJCK* a,SJCK* b) {
    assert(n>=0 && n<=src->len);a->data=src->data;a->len=n;
    b->data=src->data+n;b->len=src->len-n;
}
static Sint32 get_data(SJ s,Sint32 q) {(void)s;(void)q;return 0;}
static void get_chunk(SJ s,Sint32 q,Sint32 n,SJCK *c) {
    (void)s;(void)q;assert(n<=(Sint32)sizeof chunk);c->data=(Sint8*)chunk;c->len=n;
}
static void put_chunk(SJ s,Sint32 q,SJCK *c) {(void)s;assert(q==1);submitted+=c->len;}
static void unget_chunk(SJ s,Sint32 q,SJCK *c) {(void)s;(void)q;(void)c;}
static SJVT vtbl={get_data,get_chunk,put_chunk,unget_chunk};
static struct SJOBJ joint={&vtbl};
static void loop_seek(void *p) {(void)p;tell=5;}
"""+body(t,"static Sint32 adxstm_file_sectors(const ADX_STM *stm)")+"\n"+body(t,"void ADXSTM_SetEos(ADX_STM *stm, Sint32 n)")+"\n"+body(t,"void adxstmf_stat_exec(ADX_STM *stm)") + """
int main(void) {
    ADX_STM a={0};
    a.sj=&joint;a.fh=&a;a.size=54070;a.stat=2;a.bufMin=65536;a.bufMax=65536;a.maxReqSct=512;
    assert(adxstm_file_sectors(&a)==27);
    a.size=INT_MAX;assert(adxstm_file_sectors(&a)==1048576);a.size=54070;
    ADXSTM_SetEos(&a,-1);assert(a.eosSct==27);
    ADXSTM_SetEos(&a,INT_MAX); // non-loop original: logical EOS unbounded
    tell=25;adxstmf_stat_exec(&a);
    assert(requested==2 && reqCalls==1 && a.busy==1 && a.stat==2);
    tell=27;adxstmf_stat_exec(&a);
    // Last short physical sector is padded by WXCI (separate verified test).
    assert(a.stat==3 && !a.busy && submitted==4096 && reqCalls==1);
    // Loop callback has already sought before the physical EOF comparison.
    a.stat=2;a.readBytes=0;a.eosSct=15;a.eosFunc=loop_seek;
    tell=14;adxstmf_stat_exec(&a);assert(requested==1 && a.busy==1);
    tell=15;adxstmf_stat_exec(&a);
    assert(tell==5 && a.stat==2 && a.busy==1 && requested==10);
    puts("JET2_ADX_STM_EOF_LOOP_PASS");return 0;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source",type=Path,required=True,help="raw Jet2Decomp/src/CRI/adx_stmc.c")
    p.add_argument("--check",action="store_true",help="verify transform/anchors and send C to stdout")
    a=p.parse_args()
    source=materialize(a.source)
    if a.check:
        print(source);return
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)/"stm"
        subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror",
                        "-fsanitize=undefined","-x","c","-","-o",str(path)],input=source,text=True,check=True)
        subprocess.run([str(path)],check=True)

if __name__=="__main__":
    main()
