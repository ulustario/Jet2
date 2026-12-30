#!/usr/bin/env python3
"""Regressione host del registro reale CTextureSlots staged (non test GPU).

Le uniche fixture sono LoadTexture/FreeTextures per iniettare HRESULT e
contare ownership. Estrarre metodi originali evita una copia della logica.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT))
sys.dont_write_bytecode=True
import build

def make_source(staged):
    source=(staged/"JSRF/Core/CTextureSlots.cpp").read_text(encoding="latin1")
    header=(staged/"JSRF/Core/CTextureSlots.hpp").read_text(encoding="latin1")
    header=header.replace("#include <xtl.h>","")
    desc=(staged/"MUSASHI/MGameGL.hpp").read_text(encoding="latin1")
    texture_desc=re.search(r"^struct TextureDesc \{[\s\S]*?^\};",desc,re.M).group()
    record=re.search(r"^struct TextureRecord \{[\s\S]*?^\};",source,re.M).group()
    wanted={"CTextureSlots::CTextureSlots","CTextureSlots::~CTextureSlots",
      "CTextureSlots::Link","CTextureSlots::Free","CTextureSlots::getTexIndex",
      "NativeLoadTextureSlot","NativeCreateDynamicTexture","CTextureSlots::ParseTexture",
      "CTextureSlots::CreateRenderTargetKey","CTextureSlots::CreateBlankTextureKey",
      "CTextureSlots::ReleaseTexture","CTextureSlots::LoadFixedKeyTextureSized"}
    funcs={n:source[a:b] for n,a,b in build.functions(source) if n in wanted}
    if set(funcs)!=wanted:
        raise RuntimeError(f"Staging incompleto: {wanted-set(funcs)}")
    constants=re.search(r"static constexpr UINT kInvalidTextureKey=.*?;\s*static constexpr int kMaxTextureRefs=.*?;",source,re.S).group()
    keys=re.search(r"^static UINT g_fixedTextureKeys.*?;",source,re.M).group()
    prologue=r'''
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
using UINT=uint32_t;using DWORD=uint32_t;using WORD=uint16_t;using BOOL=int;
constexpr BOOL TRUE=1,FALSE=0;
'''
    provider=r'''
// Solo boundary iniettato per HRESULT. Non è un renderer né un fake di gioco.
struct LoadOutcome {
    bool allocated[500]{};
    bool fail=false;
    unsigned loads=0,frees=0;
    DWORD lastFlags=0;
    int LoadTexture(UINT slot,TextureDesc* desc){
        assert(slot<500&&desc);
        ++loads;lastFlags=desc->flags;
        allocated[slot]=true; // prova anche cleanup di allocazione parziale
        return fail?-1:0;
    }
    void FreeTextures(UINT slot){
        assert(slot<500);++frees;allocated[slot]=false;
    }
};
static LoadOutcome backing;
static LoadOutcome* g_pMGameGLInterface=&backing;
'''
    tests=r'''
static unsigned occupied(const CTextureSlots& slots){
    unsigned count=0;for(auto active:slots.slotUsed)count+=active!=FALSE;return count;
}
static void consistent(CTextureSlots& slots,unsigned expected){
    assert(occupied(slots)==expected&&slots.freeCount==1024-int(expected));
    unsigned freeNodes=0;
    for(auto* node=slots.freeHead;node;node=node->freeNext){
        assert(++freeNodes<=1024);
        if(!node->freeNext)assert(node==slots.freeTail);
    }
    assert(freeNodes==unsigned(slots.freeCount));
    unsigned linked=0;
    for(unsigned b=0;b<256;++b){
        auto** prev=&slots.buckets[b];
        for(auto* node=*prev;node;node=node->next){
            assert(++linked<=1024&&node->prev==prev);
            assert(node->slot<500&&slots.slotUsed[node->slot]&&backing.allocated[node->slot]);
            assert(node->refCount>0&&(node->key&255)==b);
            prev=&node->next;
        }
        assert(slots.bucketTails[b]==prev);
    }
    assert(linked==expected);
}
int main(){
    CTextureSlots slots;
    consistent(slots,0);
    backing.fail=true;
    const auto previousKey=slots.lastKey;
    assert(slots.CreateRenderTargetKey(512)==kInvalidTextureKey);
    assert(slots.lastKey==previousKey&&backing.loads==1&&backing.frees==1);
    consistent(slots,0);
    backing.fail=false;
    assert(slots.CreateBlankTextureKey(3)==kInvalidTextureKey);
    assert(backing.loads==1);
    auto k=slots.CreateRenderTargetKey(512);assert(k==0x10001&&backing.lastFlags==0x21002);
    auto blank=slots.CreateBlankTextureKey(32);assert(blank==0x10002&&backing.lastFlags==0x20806);
    consistent(slots,2);
    UINT keys[256]={k,blank};
    for(unsigned i=2;i<256;++i){keys[i]=slots.CreateRenderTargetKey(128);assert(keys[i]!=kInvalidTextureKey);}
    consistent(slots,256);
    unsigned calls=backing.loads;
    assert(slots.CreateRenderTargetKey(128)==kInvalidTextureKey&&backing.loads==calls);
    const auto freed=keys[37];slots.ReleaseTexture(freed);consistent(slots,255);
    assert(slots.CreateRenderTargetKey(128)==freed);
    consistent(slots,256);
    for(auto key:keys)slots.ReleaseTexture(key);
    slots.ReleaseTexture(kInvalidTextureKey);slots.ReleaseTexture(k);
    consistent(slots,0);

    // Pool 1024 ma slot fisici 500. Il registro non deve mai inserire 500
    // come indice valido, e le reference non cambiano la conta free list.
    TextureRecord record{};record.desc.dimensions=32;record.desc.flags=6;
    for(unsigned i=0;i<500;++i){record.key=0x20000+i;assert(slots.ParseTexture(&record)==record.key);}
    consistent(slots,500);
    record.key=0x30000;calls=backing.loads;
    assert(slots.ParseTexture(&record)==kInvalidTextureKey&&backing.loads==calls);
    assert(slots.CreateBlankTextureKey(32)==kInvalidTextureKey&&backing.loads==calls);
    record.key=0x20010;assert(slots.ParseTexture(&record)==record.key&&backing.loads==calls);
    slots.ReleaseTexture(record.key);consistent(slots,500);
    slots.ReleaseTexture(record.key);consistent(slots,499);
    for(unsigned i=0;i<500;++i)slots.ReleaseTexture(0x20000+i);
    consistent(slots,0);

    // Il fixed-key sized invalida la vecchia risorsa se la sostituzione
    // fallisce dopo aver distrutto/allocato una parte della texture.
    static uint8_t mark[1024u*1024u];
    assert(slots.LoadFixedKeyTextureSized(0,mark,sizeof mark));consistent(slots,1);
    backing.fail=true;
    assert(!slots.LoadFixedKeyTextureSized(0,mark,sizeof mark));
    assert(slots.getTexIndex(0x102)==-1);consistent(slots,0);
    backing.fail=false;
    g_pMGameGLInterface=nullptr;
    assert(slots.CreateRenderTargetKey(32)==kInvalidTextureKey);
    assert(!slots.LoadFixedKeyTextureSized(0,mark,sizeof mark));
    consistent(slots,0);
    std::puts("JET2_NATIVE_TEXTURE_SLOT_LIFETIME PASS");
}
'''
    order=["CTextureSlots::CTextureSlots","CTextureSlots::~CTextureSlots","CTextureSlots::Link","CTextureSlots::Free","CTextureSlots::getTexIndex","NativeLoadTextureSlot","NativeCreateDynamicTexture","CTextureSlots::ParseTexture","CTextureSlots::CreateRenderTargetKey","CTextureSlots::CreateBlankTextureKey","CTextureSlots::ReleaseTexture","CTextureSlots::LoadFixedKeyTextureSized"]
    return "\n".join([prologue,header,texture_desc,record,provider,constants,keys]+[funcs[n] for n in order]+[tests])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--staged",required=True,type=Path,help="Directory src dello staging prepare_game.py")
    parser.add_argument("--cxx",default="g++")
    args=parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="jet2-slot-lifetime-") as tmp:
        src=Path(tmp)/"test.cpp";exe=Path(tmp)/"test"
        src.write_text(make_source(args.staged),encoding="latin1")
        subprocess.run([args.cxx,"-std=c++17","-O1","-g","-fsanitize=address,undefined","-fno-sanitize-recover=all","-UNDEBUG",str(src),"-o",str(exe)],check=True)
        subprocess.run([str(exe)],check=True)

if __name__=="__main__":
    main()
