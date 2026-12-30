#!/usr/bin/env python3
"""Regressione host: esegue i corpi reali staged readTitle/freeTitle e readLogo/freeLogo con ledger sintetico.
Non simula successo guest: controlla solo ownership e transizioni della macchina a stati.
"""
import argparse
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile

def body(source, signature):
    assert source.count(signature) == 1, signature
    start = source.index(signature)
    i = source.index("{", start)
    depth = 1
    while depth:
        i += 1
        depth += (source[i] == "{") - (source[i] == "}")
    return source[start:i + 1]

PRE = r'''
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <cstring>
#include <new>
using DWORD=unsigned;
using UINT=unsigned;
using BOOL=int;
constexpr BOOL TRUE=1,FALSE=0;
constexpr unsigned MEM_RELEASE=0x8000;
static std::set<void*> rawOwners;
static unsigned allocs, frees, modelDeletes, textureReleases, datCalls, binCalls, demoCalls;
static int rejectPhase;
static bool awaitRead;
static bool VirtualFree(void* p,unsigned,unsigned type) {
    assert(p&&type==MEM_RELEASE&&rawOwners.erase(p)==1);
    std::free(p);++frees;return true;
}
struct FileSection {};
struct DemoFile {};
struct Motion {};
struct CModel {UINT* partTextures=nullptr;~CModel(){++modelDeletes;}};
struct TitleFile {
    BOOL loaded=0;UINT motionCount=0,partTexturesCount=0,modelCount=0,textureCount=0;
    Motion** motions=nullptr;UINT** partTextures=nullptr;
    CModel** models=nullptr;DWORD* textures=nullptr;FileSection* bin=nullptr;
};
struct LoadedDemo {DemoFile* file=nullptr;};
struct FileManager {
    DWORD titleState=0; TitleFile title{}; FileSection* titleDat=nullptr; LoadedDemo playdemo{};
    unsigned fileSize=32;
    bool BeginReadFromPath(const char*,void** dst) {
        assert(dst&&!*dst);
        void* p=std::malloc(fileSize);assert(p&&rawOwners.insert(p).second);
        *dst=p;++allocs;return true;
    }
    bool FinishRead(){return !awaitRead;}
    BOOL readTitle();void freeTitle(DWORD);
    DWORD logoTextures[2]{};UINT logoTexCount=0,logoState=0;FileSection* logoFile=nullptr;
    BOOL readLogo();void freeLogo(DWORD);
};
static const char* logoFilenames[]={"LogoE.dat"};
static bool WideLoadLogoTextures(FileSection* p,size_t bytes,DWORD* keys) {
    assert(p&&rawOwners.count(p)&&bytes==32);++datCalls;
    if(rejectPhase)return false;
    keys[0]=17;keys[1]=18;return true;
}
static const char* g_titleFileNames[]={"TitleE"};
static struct {unsigned Get(){return 0;}} g_Language;
enum eGLOBAL {UNUSED};
static struct ActMan {int GetGlobal(eGLOBAL){return 0;}} act;
static ActMan* g_lpActMan=&act;
static int wsprintf(char* dst,const char* fmt,...) {
    va_list ap;va_start(ap,fmt);auto n=std::vsnprintf(dst,256,fmt,ap);va_end(ap);return n;
}
static struct {void ReleaseTexture(DWORD key){assert(key==17||key==18);++textureReleases;}} g_textureSlots;
static bool WideParseTitleDat(TitleFile* p,const void* bytes,size_t size){
    assert(p&&rawOwners.count(const_cast<void*>(bytes))&&size==32);
    ++datCalls; if(rejectPhase==1)return false;
    assert(!p->models&&!p->textures);
    p->models=static_cast<CModel**>(::operator new(sizeof(CModel*)));
    p->models[0]=new CModel;p->modelCount=1;
    p->textures=static_cast<DWORD*>(::operator new(sizeof(DWORD)));p->textures[0]=17;p->textureCount=1;
    return true;
}
static bool WideParseTitleBin(TitleFile* p,const void* bytes,size_t size){
    assert(p&&rawOwners.count(const_cast<void*>(bytes))&&size==32);
    ++binCalls; if(rejectPhase==2)return false;
    assert(!p->partTextures&&!p->motions);
    p->partTextures=static_cast<UINT**>(::operator new(sizeof(UINT*)));
    p->partTextures[0]=nullptr;p->partTexturesCount=1;
    p->motions=static_cast<Motion**>(::operator new(sizeof(Motion*)));
    p->motions[0]=nullptr;p->motionCount=1;return true;
}
static bool WideLoadDemoSized(LoadedDemo* p,const void* bytes,size_t size){
    assert(p&&p->file==bytes&&rawOwners.count(const_cast<void*>(bytes))&&size==32);
    ++demoCalls;return rejectPhase!=3;
}
'''
POST = r'''
static void reset(int reject) {
    assert(rawOwners.empty()); allocs=frees=modelDeletes=textureReleases=datCalls=binCalls=demoCalls=0;
    rejectPhase=reject;awaitRead=false;
}
static void assert_empty(const FileManager& f){
    assert(!f.title.loaded&&!f.titleDat&&!f.title.bin&&!f.playdemo.file&&
           !f.title.models&&!f.title.textures&&!f.title.motions&&!f.title.partTextures&&rawOwners.empty()&&allocs==frees);
}
int main() {
    // Completamento non asincrono: il fall-through stock tocca tutti gli stati,
    // il DAT è liberato subito, BIN/demo restano vivi fino al freer reale.
    reset(0);FileManager good;
    assert(good.readTitle()&&good.title.loaded&&good.titleState==6);
    assert(datCalls==1&&binCalls==1&&demoCalls==1&&allocs==3&&frees==1);
    good.freeTitle(0);good.freeTitle(0);
    assert_empty(good);assert(frees==3&&modelDeletes==1&&textureReleases==1);

    // Parser rifiuta il buffer: nessun loaded, libera anche i dati precedenti,
    // non riprova il parse invalido né legge un'altra risorsa a ogni tick.
    for(int phase=1;phase<=3;++phase) {
        reset(phase);FileManager bad;
        assert(!bad.readTitle()&&bad.titleState==7);
        assert_empty(bad);
        assert(allocs==static_cast<unsigned>(phase));
        assert(datCalls==1&&binCalls==unsigned(phase>=2)&&demoCalls==unsigned(phase>=3));
        assert(!bad.readTitle()&&allocs==static_cast<unsigned>(phase));
        bad.freeTitle(0);bad.freeTitle(0);
        assert_empty(bad);
        assert(modelDeletes==unsigned(phase>=2)&&textureReleases==unsigned(phase>=2));
    }

    // Il read pendente non è errore: nessuna liberazione prematura.
    // freeCurrentFile nel gioco ha già chiamato AbandonRead prima del freer.
    reset(0);FileManager cancelled;awaitRead=true;
    assert(!cancelled.readTitle()&&cancelled.titleState==1&&allocs==1&&frees==0&&!datCalls);
    cancelled.freeTitle(0);assert_empty(cancelled);assert(frees==1);
    reset(0);FileManager startup;awaitRead=true;
    assert(!startup.readLogo()&&startup.logoState==1&&startup.logoFile&&!datCalls&&!frees);
    startup.freeLogo(0);startup.freeLogo(0);
    assert(!startup.logoFile&&!startup.logoState&&rawOwners.empty()&&frees==1&&!textureReleases);
    reset(1);
    assert(!startup.readLogo()&&startup.logoState==7&&!startup.logoFile&&!startup.logoTexCount);
    assert(!startup.readLogo()&&datCalls==1&&rawOwners.empty()&&allocs==1&&frees==1);
    startup.freeLogo(0);assert(!textureReleases);
    reset(0);
    assert(startup.readLogo()&&startup.logoState==2&&!startup.logoFile&&startup.logoTexCount==2);
    assert(startup.readLogo()&&datCalls==1&&rawOwners.empty()&&allocs==1&&frees==1);
    startup.freeLogo(0);startup.freeLogo(0);
    assert(!startup.logoTexCount&&!startup.logoState&&textureReleases==2&&frees==1);
    std::puts("JET2_STARTUP_LIFECYCLE_HOST PASS: pending, malformed, retry and cleanup");
    std::puts("JET2_TITLE_LIFECYCLE_HOST PASS: pending DAT, success, malformed DAT/BIN/demo, idempotent cleanup");
}
'''

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=None)
    parser.add_argument("--fixup", type=Path)
    args = parser.parse_args()
    repo = (args.repo or Path(__file__).resolve().parents[3]).resolve()
    fixup = args.fixup or repo / "ports/xbox360/native32_endian.py"
    spec = importlib.util.spec_from_file_location("fixup", fixup)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
    path = "JSRF/Files/TitleFiles.cpp"
    original = (repo / "Jet2Decomp/src" / path).read_bytes()
    staged = module.apply_native32_endian(path, original, repo).decode()
    reader = body(staged, "BOOL FileManager::readTitle()")
    freer = body(staged, "void FileManager::freeTitle(DWORD id)")
    assert reader.count("this->titleState=7; return FALSE;")==3
    assert "VirtualFree(this->titleDat, 0, MEM_RELEASE);" in freer
    # Verifica anche l'owner inizializzato dal costruttore reale prima di poter
    # essere liberato, senza assumere che operator new azzeri la memoria.
    path2 = "JSRF/Files/FileTypeReaders.cpp"
    ctor = module.apply_native32_endian(path2, (repo / "Jet2Decomp/src" / path2).read_bytes(), repo).decode()
    assert "this->titleState = 0; this->titleDat = NULL;" in ctor
    assert "memset(&this->playdemo, 0, sizeof(this->playdemo));" in ctor
    assert "this->logoFile = 0;" in ctor and "this->logoTexCount = 0;" in ctor
    logo = "JSRF/Files/LogoFiles.cpp"
    staged = module.apply_native32_endian(logo, (repo / "Jet2Decomp/src" / logo).read_bytes(), repo).decode()
    logo_reader = body(staged, "BOOL FileManager::readLogo()")
    logo_freer = body(staged, "void FileManager::freeLogo(DWORD id)")
    with tempfile.TemporaryDirectory(prefix="jet2-title-lifecycle-") as directory:
        path = Path(directory)
        cpp = path / "test.cpp"; binary = path / "test"
        cpp.write_text(PRE + reader + "\n" + freer + "\n" + logo_reader + "\n" + logo_freer + POST)
        subprocess.run([os.environ.get("CXX","g++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-Wno-implicit-fallthrough", "-Wno-unused-parameter",
                        "-U__BYTE_ORDER__", "-D__BYTE_ORDER__=__ORDER_BIG_ENDIAN__",
                        "-fsanitize=address,undefined", str(cpp), "-o", str(binary)], check=True)
        env = dict(os.environ); env.setdefault("ASAN_OPTIONS","detect_leaks=0")
        subprocess.run([str(binary)], env=env, check=True)

if __name__ == "__main__":
    main()
