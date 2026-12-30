"""Regression della distruzione missione: estrarre i corpi stageati, senza ricopiare il codice.
I provider esterni sono sentinelle host; non e' un test di boot del gioco o PPC."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from native32_lifecycle import apply_lifecycle_fixups

p=argparse.ArgumentParser()
p.add_argument("decomp_src",type=Path)
args=p.parse_args()
rel="JSRF/Mission/CMission.cpp"
raw=(args.decomp_src/rel).read_bytes()
result=apply_lifecycle_fixups(rel,raw).decode("latin-1")
ctor=result.split("CMission::CMission(",1)[1].split("// Address:",1)[0]
for item in ("resources=nullptr;","resourceCnt=resourcePendingIndex=0;","resourceLoading=0;",
             "bin=nullptr;","stageId=0xffffffffu;","stageFile=nullptr;"):
    assert item in ctor,item
try:
    apply_lifecycle_fixups(rel,b"changed source")
except RuntimeError:
    pass
else:
    raise AssertionError("mismatch di origine non rilevato")
def extract(sig):
    return result.split(sig,1)[1].split("// Address:",1)[0]
dtor="CMission::~CMission() {"+extract("CMission::~CMission() {")
create="void CMission::CreateStage() {"+extract("void CMission::CreateStage() {")
assert dtor.index("freeCurrentFile();")<dtor.index("operator delete(resources);")
fixture=r'''
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <new>
#include <vector>
#include <utility>
using UINT=unsigned;
enum eACTID { eACTID_MISSIONOBJECTMANAGER=1 };
enum eACTFLAG { NONE };
enum eGLOBAL { G };
enum eFILETYPE { eFILETYPE_STAGE1, eFILETYPE_MISSIONBIN, eFILETYPE_MISSIONDAT };
enum {eTIMER_MISSION};
struct Resource { unsigned a,b; };
struct StageBin {};
struct CMission;
static unsigned resourceDeletes=0,stages=0,abandoned=0,freeBins=0;
static void* watched=nullptr;
// Traccia solo il buffer privato di ciascuna missione; nessuna interposizione nel gioco.
void tracked_delete(void* p) {
    if(p){ assert(p==watched); assert(resourceDeletes==0); ++resourceDeletes; ::operator delete(p); watched=nullptr; }
}
struct CStage {
    CStage(CMission*,eACTID,eACTFLAG,StageBin*) { ++stages; }
    ~CStage(){--stages;}
    static void* operator new(size_t){alignas(CStage) static unsigned char storage[sizeof(CStage)];return storage;}
    static void operator delete(void*){}
};
struct CMissionObjectManager {void FreeSingletons(){} void InitSingletons(){}};
struct Act {void* GetAction(eACTID){return nullptr;} unsigned GetGlobal(eGLOBAL){return 0;}} act,*g_lpActMan=&act;
struct StageRegions {void SetVisuals(void*){}} g_stageRegions;
struct ResourceManager {
    std::vector<std::pair<eFILETYPE,unsigned>> freed;
    void FreeResource(eFILETYPE type,unsigned id){assert(id!=~0u);freed.emplace_back(type,id);}
} g_ResourceManager;
struct Save {void ResetTimer(int){}} g_SaveData;
void freeCurrentFile(){++abandoned;}
void EndAllEffects(){}
void ClearSoundSources(){}
static CMission* next=nullptr;
CMission* nextMission(){return next;}
struct CMission {
    Resource* resources=nullptr;
    unsigned resourceCnt=0,resourcePendingIndex=0,resourceLoading=0,hasPendingLoaderCmd=0;
    unsigned stageId=~0u,missionId=123,keepStage=0,setupProgress=0,nextSwitcherFunction=0;
    StageBin* stageFile=nullptr;
    ~CMission();
    void FreeBinData(){++freeBins;}
    void CreateStage();
};
'''
# Sostituzione locale solo per contare la reale operazione nel corpo originale.
fixture += dtor.replace("operator delete(resources)","tracked_delete(resources)")
fixture += create.replace("operator delete(resources)","tracked_delete(resources)")
fixture += r'''
static void reset(){
    assert(!watched);resourceDeletes=0;abandoned=0;freeBins=0;
    stages=0;g_ResourceManager.freed.clear();next=nullptr;
}
static void alloc(CMission& m){
    assert(!watched);m.resources=static_cast<Resource*>(::operator new(9*sizeof(Resource)));
    watched=m.resources;m.resourceCnt=9;m.resourcePendingIndex=3;m.resourceLoading=1;
}
static unsigned stageFrees(){
    unsigned n=0;for(auto p:g_ResourceManager.freed)if(p.first==eFILETYPE_STAGE1)++n;return n;
}
int main(){
    // Prima del BIN: nessuna liberazione di uno stage non identificato.
    reset();{CMission m;} assert(resourceDeletes==0&&stageFrees()==0&&freeBins==1);
    // Interruzione a setupProgress2: buffer privato rilasciato esattamente una volta.
    reset();{CMission m;m.setupProgress=2;m.stageId=2;m.hasPendingLoaderCmd=1;alloc(m);}
    assert(resourceDeletes==1&&abandoned==1&&stageFrees()==1&&freeBins==1);
    // Creazione normale: il successivo distruttore non rilascia ancora il buffer.
    reset();{CMission m;m.stageId=3;alloc(m);m.CreateStage();
        assert(resourceDeletes==1&&m.resources==nullptr&&m.resourceCnt==0&&m.resourceLoading==0);}
    assert(resourceDeletes==1&&stageFrees()==1&&stages==1);
    // Missione successiva sullo stesso stage: mantenere la risorsa condivisa.
    reset();{CMission other;other.stageId=4;other.missionId=123;other.setupProgress=1;next=&other;
        {CMission m;m.stageId=4;alloc(m);} assert(stageFrees()==0&&resourceDeletes==1&&other.nextSwitcherFunction==3);
        next=nullptr;}
    // keepStage preservato.
    reset();{CMission m;m.stageId=5;m.keepStage=1;alloc(m);} assert(stageFrees()==0&&resourceDeletes==1);
    std::puts("XENON_MISSION_ABORT_HOST PASS: pre-BIN, partial resource list, normal create, shared and kept stage");
}
'''
with tempfile.TemporaryDirectory() as td:
    src=Path(td)/"test.cpp"
    src.write_text(fixture)
    exe=Path(td)/"test"
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++17","-fsanitize=address,undefined","-fno-omit-frame-pointer","-g",str(src),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
