// Gate isolato della sequenza di caricamento missione stock fino a setupProgress 2.
// Non avvia titolo/cache builder, non esegue setupFromBin né disegna una scena.
#include "JSRF/Event/Action.hpp"
#include "JSRF/Event/ActSequence.hpp"
#include "JSRF/Files/Files.hpp"
#include "JSRF/Files/FileManager.hpp"
#include "JSRF/Files/MissionDatFile.hpp"
#include "JSRF/Mission/CMission.hpp"
#include "JSRF/Mission/CProgressObject.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Core/CBatchBuffer.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" void jet2_core_log(const char*);
extern "C" int Jet2LifecycleClean();

namespace {
constexpr UINT chapter=3, missionNumber=4, missionID=(chapter<<16)|missionNumber, stageID=1;

bool fixture_ready() {
    // Impedisce l'uso involontario di file commerciali o del salvataggio utente.
    constexpr char marker[]="JET2_MISSION_FIXTURE_V1\n";
    FILE* f=std::fopen("game:/fixture/synthetic_mission.id","rb");
    if(!f)return false;
    char data[sizeof marker]{};
    const auto got=std::fread(data,1,sizeof data,f);
    bool ok=got==sizeof(marker)-1 && !std::memcmp(data,marker,sizeof(marker)-1) && !std::ferror(f);
    std::fclose(f);
    return ok && !setenv("JSRF_DATA","game:/fixture",1) && !setenv("JSRF_SAVE","game:/fixture/save",1);
}

int finish(int code,const char* why) {
    if(code)jet2_core_log(why);
    // Il gate esce prima di ReturnFromStoryOrVsMission, che normalmente
    // libera i due mark di default; ripetere quel rilascio reale, non un mock.
    if(g_lpActMan && g_lpActMan->m_lpActExecRoot &&
       g_lpActMan->GetAction(eACTID_FILEMANAGER) && !IsReadPending() &&
       FileCheck(eFILETYPE_MARKDEFAULT,0)) FileFree(eFILETYPE_MARKDEFAULT,0);
    delete g_lpActMan;
    g_lpActMan=nullptr;
    if(!Jet2LifecycleClean()) {
        jet2_core_log("JET2_SYNTHETIC_MISSION FAIL: shutdown ownership");
        return 90;
    }
    if(!code)jet2_core_log("JET2_SYNTHETIC_MISSION PASS: original mission BIN/DAT, mark defaults, Stage1/2, setupProgress2, clean shutdown");
    return code;
}

bool loaded_bin(const CMission* m) {
    auto* p=static_cast<MissionBin*>(FileGet(eFILETYPE_MISSIONBIN,missionID,0,0));
    return p && p==m->bin && p->stageId==stageID && p->totalTags==1 &&
           p->multipleControllers==0 && p->professorKMode==0 && p->resources.count==0;
}
bool loaded_dat() {
    auto* head=static_cast<MissionDatRecordHead*>(FileGet(eFILETYPE_MISSIONDAT,missionID,0,0));
    auto* mesh=static_cast<BatchDrawRecord*>(FileGet(eFILETYPE_MISSIONDAT,missionID,1,0));
    return head && head->index==0 && mesh && mesh->primCount==1;
}
bool loaded_mark() {
    if(!FileGet(eFILETYPE_MARKDEFAULT,0,0,0) || !g_lpActMan->GetGlobal(eGLOBAL_MARKDEFAULTLOADED))return false;
    int a=g_textureSlots.getTexIndex(0x102), b=g_textureSlots.getTexIndex(0x103);
    if(a<0||b<0||a==b||a>=g_textureCount||b>=g_textureCount||!g_textures||!g_textures[a]||!g_textures[b])return false;
    D3DSURFACE_DESC da{},db{};
    D3DTexture_GetLevelDesc(g_textures[a],0,&da);
    D3DTexture_GetLevelDesc(g_textures[b],0,&db);
    return da.Width==1024 && da.Height==1024 && db.Width==1024 && db.Height==1024;
}
bool loaded_stage(const CMission* m,bool both) {
    auto* p=static_cast<StageBin*>(FileGet(eFILETYPE_STAGE1,stageID,0,0));
    if(!p||p!=m->stageFile||p->modelCnt!=2||!p->fileBuf||!p->fileVisuals||
       p->fileVisuals->count!=1||!p->modelSets||!p->models||
       !p->stageTBinBuf||!p->backdropMotions[0][0]||p->extraTextureCount!=1) return false;
    if(p->fileBuf->modelSetStarts[0]!=0||p->fileBuf->modelSetStarts[1]!=1||
       p->fileBuf->modelSetStarts[2]!=2) return false;
    if(!p->IsGroupLoaded(0)||!p->modelSets[0].list||!p->modelSets[0].handle||
       p->modelSets[0].list->count!=1||p->modelSets[0].list->models[0]!=0||!p->models[0].model) return false;
    if(!both) return !p->IsGroupLoaded(1)&&!p->modelSets[1].list;
    return p->IsGroupLoaded(1)&&p->modelSets[1].list&&p->modelSets[1].handle&&
           p->modelSets[1].list->count==1&&p->modelSets[1].list->models[0]==1&&p->models[1].model;
}
}
int main() {
    if(!fixture_ready()) { jet2_core_log("JET2_SYNTHETIC_MISSION FAIL: fixture marker or isolation"); return 1; }
    g_lpActMan=new CActMan(nullptr,0);
    if(!g_lpActMan||g_lpActMan->m_InitState<0) return finish(2,"JET2_SYNTHETIC_MISSION FAIL: constructor");
    g_lpActMan->Init();
    auto* seq=static_cast<CActSequence*>(g_lpActMan->GetAction(eACTID_ACTSEQUENCE));
    if(!seq||!g_lpActMan->m_lpActExecRoot||seq->m_NextMethod!=eSEQUENCE_Init)
        return finish(3,"JET2_SYNTHETIC_MISSION FAIL: root/sequence");
    // Completa il vero Init. Non prosegue nell'avvio commerciale: il gate
    // seleziona esplicitamente il normale ingresso story per il test sintetico.
    for(unsigned tick=0;seq->m_NextMethod==eSEQUENCE_Init && tick<480;++tick) {
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal) return finish(4,"JET2_SYNTHETIC_MISSION FAIL: boot scheduler fatal");
        Sleep(1);
    }
    if(seq->m_NextMethod!=eSEQUENCE_StartBuildCache||!g_lpProgress||
       g_lpActMan->GetGlobal(eGLOBAL_SAVELOADERR)!=0||IsReadPending())
        return finish(5,"JET2_SYNTHETIC_MISSION FAIL: original Init did not complete");
    g_lpActMan->SetGlobal(eGLOBAL_CHAPTER,chapter);
    g_lpActMan->SetGlobal(eGLOBAL_MISSIONDIGITS34,missionNumber);
    g_lpActMan->SetGlobal(eGLOBAL_ISENDING,0);
    // 0xB seleziona il modo normale di CMissionManager (non demo/debug).
    g_lpActMan->SetGlobal(static_cast<eGLOBAL>(0xB),0);
    seq->m_NextMethod=eSEQUENCE_PrepareStoryOrVsMission;
    jet2_core_log("JET2_SYNTHETIC_MISSION ENTRY: explicit story selection, cache/title omitted");
    bool seenBin=false,seenDat=false,seenMark=false,seenStage1=false;
    for(unsigned tick=0;tick<1200;++tick) {
        // Il manager padre esegue prima del figlio. WaitStage2 raggiunge 2
        // nel figlio; il gate esce subito, PRIMA del giro successivo (setup3).
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal) return finish(6,"JET2_SYNTHETIC_MISSION FAIL: mission scheduler fatal");
        auto* mgr=static_cast<CMissionManager*>(g_lpActMan->GetAction(eACTID_MISSIONMANAGER));
        auto* m=static_cast<CMission*>(g_lpActMan->GetAction(eACTID_MISSION));
        if(!m) { Sleep(1); continue; }
        if(!mgr||m->getParentAction()!=mgr||m->missionId!=missionID||m->setupProgress>2)
            return finish(7,"JET2_SYNTHETIC_MISSION FAIL: wrong manager/mission or setup3 reached");
        if(!seenBin&&m->setupProgress>=1) {
            if(!loaded_bin(m))return finish(8,"JET2_SYNTHETIC_MISSION FAIL: BIN");
            seenBin=true; jet2_core_log("JET2_SYNTHETIC_MISSION BIN: actual file, one tag, stage 01");
        }
        if(seenBin&&!seenDat&&FileCheck(eFILETYPE_MISSIONDAT,missionID)) {
            if(!loaded_dat())return finish(9,"JET2_SYNTHETIC_MISSION FAIL: DAT");
            seenDat=true; jet2_core_log("JET2_SYNTHETIC_MISSION DAT: actual tag record and triangle mesh");
        }
        if(seenDat&&!seenMark&&FileCheck(eFILETYPE_MARKDEFAULT,0)) {
            if(!loaded_mark())return finish(10,"JET2_SYNTHETIC_MISSION FAIL: mark defaults");
            seenMark=true; jet2_core_log("JET2_SYNTHETIC_MISSION MARK: two actual textures, keys 102/103");
        }
        if(seenMark&&!seenStage1&&m->nextSwitcherFunction>=0xB) {
            if(!loaded_stage(m,false))return finish(11,"JET2_SYNTHETIC_MISSION FAIL: Stage1 or Stage2 not deferred");
            seenStage1=true; jet2_core_log("JET2_SYNTHETIC_MISSION STAGE1: first real model set only, extra model/motion");
        }
        if(m->setupProgress==2) {
            // IsGroupLoaded diventa vero nell'ultimo case1 di readStage2,
            // prima che il reader chiuda la transazione al giro successivo.
            // Completa SOLO il FileManager reale, mai il manager missione
            // che eseguirebbe setup3. Nessun campo di stato viene alterato.
            auto* file=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
            if(!file)return finish(12,"JET2_SYNTHETIC_MISSION FAIL: FileManager missing");
            for(unsigned pass=0;IsReadPending()&&pass<4;++pass) file->Exec0Default();
            if(!seenBin||!seenDat||!seenMark||!seenStage1||m->nextSwitcherFunction!=0xD||
               mgr->execSwitchValue!=1||!FileCheck(eFILETYPE_STAGE2,stageID)||!loaded_stage(m,true)||
               !loaded_bin(m)||!loaded_dat()||!loaded_mark()||IsReadPending())
                return finish(12,"JET2_SYNTHETIC_MISSION FAIL: Stage2/setupProgress2 or resource validation");
            jet2_core_log("JET2_SYNTHETIC_MISSION STAGE2: deferred model set loaded, setupProgress2 before setup3");
            return finish(0,nullptr);
        }
        Sleep(1);
    }
    return finish(13,"JET2_SYNTHETIC_MISSION FAIL: timeout");
}
