// Gate isolato della sequenza di caricamento missione stock fino a setupProgress 2.
// Baseline: non avvia titolo/cache builder, setupFromBin o draw.
// JET2_SYNTHETIC_STAGE_VISIBILITY: target separato, un tick addizionale setup3.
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
#if defined(JET2_SYNTHETIC_STAGE_VISIBILITY)
#include "stage_visibility_oracle.hpp"
#endif
#if defined(JET2_SYNTHETIC_STAGE_FRAME)
#if !defined(JET2_SYNTHETIC_STAGE_VISIBILITY) || defined(JET2_SYNTHETIC_CHARACTER_SCRIPT)
#error Stage frame requires stage visibility and its own distinct fixture
#endif
#include "stage_frame_oracle.hpp"
#endif
#if defined(JET2_SYNTHETIC_STAGE_FLOOR)
#if !defined(JET2_SYNTHETIC_STAGE_VISIBILITY) || defined(JET2_SYNTHETIC_STAGE_FRAME) || defined(JET2_SYNTHETIC_CHARACTER_SCRIPT)
#error Stage floor requires stage visibility and its own distinct fixture
#endif
#include "stage_floor_oracle.hpp"
#endif
#if defined(JET2_SYNTHETIC_STAGE_VISIBILITY)
#include "JSRF/Mission/MissionObjectManager.hpp"
#endif

extern "C" void jet2_core_log(const char*);
extern "C" int Jet2LifecycleClean();
#if defined(JET2_SYNTHETIC_CHARACTER_SCRIPT)
#ifndef JET2_SYNTHETIC_STAGE_VISIBILITY
#error Character script requires the validated stage visibility gate
#endif
#include "character_script_oracle.hpp"
#endif
#if defined(JET2_SYNTHETIC_PLAYER_SPAWN)
#if !defined(JET2_SYNTHETIC_STAGE_VISIBILITY) || defined(JET2_SYNTHETIC_CHARACTER_SCRIPT) || defined(JET2_SYNTHETIC_STAGE_FLOOR) || defined(JET2_SYNTHETIC_STAGE_FRAME)
#error Player spawn requires stage visibility and its own distinct fixture
#endif
#include "player_spawn_oracle.hpp"
#endif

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
#if defined(JET2_SYNTHETIC_STAGE_VISIBILITY)
    if(!ok)return false;
    constexpr char stageMarker[]="JET2_STAGE_VISIBILITY_FIXTURE_V1\n";
    FILE* sf=std::fopen("game:/fixture/synthetic_stage_visibility.id","rb");
    if(!sf)return false;
    char stageData[sizeof stageMarker]{};
    const auto stageGot=std::fread(stageData,1,sizeof stageData,sf);
    ok=stageGot==sizeof(stageMarker)-1 && !std::memcmp(stageData,stageMarker,sizeof(stageMarker)-1) && !std::ferror(sf);
    std::fclose(sf);
#endif
#if defined(JET2_SYNTHETIC_CHARACTER_SCRIPT)
    if(!ok)return false;
    constexpr char characterMarker[]="JET2_CHARACTER_SCRIPT_FIXTURE_V1\n";
    FILE* cf=std::fopen("game:/fixture/synthetic_character_script.id","rb");
    if(!cf)return false;
    char charData[sizeof characterMarker]{};
    const auto charGot=std::fread(charData,1,sizeof charData,cf);
    ok=charGot==sizeof(characterMarker)-1 && !std::memcmp(charData,characterMarker,sizeof(characterMarker)-1) && !std::ferror(cf);
    std::fclose(cf);
#elif defined(JET2_SYNTHETIC_PLAYER_SPAWN)
    if(!ok)return false;
    constexpr char spawnMarker[]="JET2_PLAYER_SPAWN_FIXTURE_V1\n";
    FILE* pf=std::fopen("game:/fixture/synthetic_player_spawn.id","rb");
    if(!pf)return false;
    char spawnData[sizeof spawnMarker]{};
    const auto spawnGot=std::fread(spawnData,1,sizeof spawnData,pf);
    ok=spawnGot==sizeof(spawnMarker)-1 && !std::memcmp(spawnData,spawnMarker,sizeof(spawnMarker)-1) && !std::ferror(pf);
    std::fclose(pf);
#endif
#if defined(JET2_SYNTHETIC_STAGE_FRAME)
    if(!ok)return false;
    constexpr char frameMarker[]="JET2_STAGE_FRAME_FIXTURE_V1\n";
    FILE* ff=std::fopen("game:/fixture/synthetic_stage_frame.id","rb");if(!ff)return false;
    char frameData[sizeof frameMarker]{};
    const auto frameGot=std::fread(frameData,1,sizeof frameData,ff);
    ok=frameGot==sizeof(frameMarker)-1&&!std::memcmp(frameData,frameMarker,sizeof(frameMarker)-1)&&!std::ferror(ff);
    std::fclose(ff);
#endif
#if defined(JET2_SYNTHETIC_STAGE_FLOOR)
    if(!ok)return false;
    constexpr char floorMarker[]="JET2_STAGE_FLOOR_FIXTURE_V1\n";
    FILE* fl=std::fopen("game:/fixture/synthetic_stage_floor.id","rb");if(!fl)return false;
    char floorData[sizeof floorMarker]{};
    const auto floorGot=std::fread(floorData,1,sizeof floorData,fl);
    ok=floorGot==sizeof(floorMarker)-1&&!std::memcmp(floorData,floorMarker,sizeof(floorMarker)-1)&&!std::ferror(fl);
    std::fclose(fl);
#endif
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
#if defined(JET2_SYNTHETIC_STAGE_VISIBILITY)
    if(g_stageRegions.visuals || g_missionGeometry || g_graphSearch) {
        jet2_core_log("JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: stage singleton shutdown");
        return 91;
    }
#if defined(JET2_SYNTHETIC_CHARACTER_SCRIPT)
    if(!code)jet2_core_log("JET2_SYNTHETIC_CHARACTER_SCRIPT PASS: stock mission script, real character resources, wait/free and clean shutdown");
#elif defined(JET2_SYNTHETIC_PLAYER_SPAWN)
    if(!code)jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN PASS: CMD73, physics, CMD77, release and clean shutdown");
#elif defined(JET2_SYNTHETIC_STAGE_FRAME)
    if(!code)jet2_core_log("JET2_SYNTHETIC_STAGE_FRAME PASS: real setup3 CStage phase0, two loaded textured models, original swapDefault/capture, visibility, clean shutdown");
#elif defined(JET2_SYNTHETIC_STAGE_FLOOR)
    if(!code)jet2_core_log("JET2_SYNTHETIC_STAGE_FLOOR PASS: real CStage registered floor, QueryStage/TraceSegment/NearestContact, clean shutdown");
#else
    if(!code)jet2_core_log("JET2_SYNTHETIC_STAGE_VISIBILITY PASS: real setupProgress3, CStage tick, visibility, clean shutdown");
#endif
#else
    if(!code)jet2_core_log("JET2_SYNTHETIC_MISSION PASS: original mission BIN/DAT, mark defaults, Stage1/2, setupProgress2, clean shutdown");
#endif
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
#if defined(JET2_SYNTHETIC_STAGE_FRAME)
    if(!Jet2EnableStageCapture()){jet2_core_log("JET2_SYNTHETIC_STAGE_FRAME FAIL: capture opt-in before constructor");return 20;}
#endif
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
#if defined(JET2_SYNTHETIC_STAGE_VISIBILITY)
            // Stesso percorso originale, stesso stato verificato 2. Il prossimo
            // tick del padre esegue finishMissionLoad -> setupFromBin -> CreateStage.
            // Non chiamiamo setupFromBin direttamente e non costruiamo CStage fittizi.
            auto* stage=static_cast<StageBin*>(m->stageFile);
            if(!stage || g_stageRegions.visuals || g_missionGeometry || g_graphSearch ||
               g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER) || stage->animGroup!=0 ||
               stage->backdropFrames[0][0]!=0.0f)
                return finish(14,"JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: pre-setup3 state");
            jet2_core_log("JET2_SYNTHETIC_STAGE_VISIBILITY ENTRY: one original scheduler tick");
            g_lpActMan->ActionExec();
            if(g_lpActMan->m_bFatal || g_lpActMan->GetAction(eACTID_MISSION)!=m ||
               g_lpActMan->GetAction(eACTID_MISSIONMANAGER)!=mgr)
                return finish(15,"JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: setup scheduler");
            auto* stageMgr=g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
            if(m->setupProgress!=3 || mgr->execSwitchValue!=7 ||
               m->nextSwitcherFunction!=0xF || !stageMgr || stageMgr->getParentAction()!=m ||
               !g_missionGeometry || !g_graphSearch || m->resources ||
               m->stageFile!=stage || !loaded_stage(m,true) || IsReadPending())
                return finish(16,"JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: setup3/CreateStage");
            jet2_core_log("JET2_SYNTHETIC_STAGE_VISIBILITY SETUP3: real manager, stage and geometry singletons");
            // Solo CStage::Exec0Default avanza questa motion nel percorso story.
            // Il frame deve essere 0.005 dopo un tick, non solo il puntatore non nullo.
            const float frame=stage->backdropFrames[0][0];
            if(!(frame>0.00499f && frame<0.00501f))
                return finish(17,"JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: actual CStage tick");
            for(unsigned id=eACTID_PLAYER_MIN;id<=eACTID_PLAYER_MAX;++id)
                if(g_lpActMan->GetAction(static_cast<eACTID>(id)))
                    return finish(18,"JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: unexpected player");
            if(!Jet2CheckLoadedStageVisibility(stage))
                return finish(19,"JET2_SYNTHETIC_STAGE_VISIBILITY FAIL: actual region/visibility oracle");
            jet2_core_log("JET2_SYNTHETIC_STAGE_VISIBILITY REGION: center/border/outside, bitmap reset, actual CStage motion tick");
#if defined(JET2_SYNTHETIC_CHARACTER_SCRIPT)
            // Variante distinta: prosegue nel normale RunCmds (0xF). Le
            // operazioni sono lette da Mission.bin, nessuna iniezione di stato.
            if(const char* failure=jet2_character_fixture::run(m,mgr))
                return finish(20,failure);
#elif defined(JET2_SYNTHETIC_PLAYER_SPAWN)
            if(const char* failure=jet2_spawn_fixture::run(m,mgr))
                return finish(23,failure);
#elif defined(JET2_SYNTHETIC_STAGE_FRAME)
            if(!Jet2CheckStageFrame(m,stage))
                return finish(21,"JET2_SYNTHETIC_STAGE_FRAME FAIL: stock stage draw/capture or pixel oracle");
#elif defined(JET2_SYNTHETIC_STAGE_FLOOR)
            jet2_core_log("JET2_SYNTHETIC_STAGE_FLOOR ENTRY: actual CStage registered collision floor");
            if(!Jet2CheckLoadedStageFloor(stage))
                return finish(22,"JET2_SYNTHETIC_STAGE_FLOOR FAIL: actual collision query or ray oracle");
            jet2_core_log("JET2_SYNTHETIC_STAGE_FLOOR RAYS: two real floor hits, outside/backface/mask misses");
#else
            // Non eseguire il prossimo stato missione e non renderizzare.
#endif
#endif
            return finish(0,nullptr);
        }
        Sleep(1);
    }
    return finish(13,"JET2_SYNTHETIC_MISSION FAIL: timeout");
}
