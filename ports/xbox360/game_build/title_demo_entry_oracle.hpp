// Gate primo ingresso demo del titolo. Usare solo con il vero handoff
// del logo/cache; nessuna iniezione di stato, nessun bypass ADX.
#pragma once
#include "JSRF/Event/Action.hpp"
#include "JSRF/Event/ActSequence.hpp"
#include "JSRF/Menu/CUncoveredPauseMenu.hpp"
#include "JSRF/Menu/CTitleScreen.hpp"
#include "JSRF/Menu/CTitleScreenHost.hpp"
#include "JSRF/Files/Files.hpp"
#include "JSRF/Files/LoadedFiles.hpp"
#include "JSRF/Files/CResourceManager.hpp"
#include "JSRF/Mission/CMission.hpp"
#include "JSRF/Mission/MissionObjectManager.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Stage/CStageRegions.hpp"
#include "JSRF/Sound/CTrtADXStreamManagerXbox.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
#include "title_visual_oracle.hpp"
#define JET2_TITLE_DEMO_TEST_DURATION jet2_title_visual::duration
#elif defined(JET2_SYNTHETIC_TITLE_MENU_INPUT)
#include "title_menu_input_oracle.hpp"
#define JET2_TITLE_DEMO_TEST_DURATION jet2_title_menu_input::duration
#else
#define JET2_TITLE_DEMO_TEST_DURATION 60
#endif
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
#include "title_replay_oracle.hpp"
#endif
extern "C" void jet2_core_log(const char*);
extern "C" unsigned long HostFrameNumber();
unsigned long HostTicks();
extern "C" int ADXT_GetNumSmplObuf(ADX_TALK*,int);
extern "C" int ADXT_GetStat(ADX_TALK*);
extern "C" int ADXT_GetErrCode(ADX_TALK*);
extern "C" void ADXT_GetTimeSfreq(ADX_TALK*,int*,int*);
extern "C" void ADXCRS_Lock();
extern "C" void ADXCRS_Unlock();

inline bool title_demo_entry_fixture_ready() {
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
    if(!jet2_title_visual::fixture_ready())return false;
#endif
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
    if(!jet2_title_menu_input::fixture_ready())return false;
#endif
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
    if(!jet2_title_replay::fixture_ready())return false;
#endif
    constexpr char marker[]="JET2_TITLE_DEMO_ENTRY_FIXTURE_V1\n";
    FILE* f=std::fopen("game:/fixture/synthetic_title_demo_entry.id","rb");
    if(!f)return false;
    char actual[sizeof marker]{};
    const bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(marker)-1&&
        !std::memcmp(actual,marker,sizeof(marker)-1)&&!std::ferror(f);
    std::fclose(f);
    if(!ok)return false;
    f=std::fopen("game:/fixture/Media/Z_ADX/BGM/title.adx","rb");
    if(!f)return false;
    unsigned char header[52]{};
    bool valid=std::fread(header,1,sizeof header,f)==sizeof header;
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
    // Il gate menu ha 180 tick e tre letture PPM reali; a 11.5 FPS WARP
    // la fixture da 10 s finiva prima del distruttore del titolo.
    // 60 s finite: 2,880,000 sample/channel, 48 kHz stereo, ADX v3.
    const unsigned char expected[]={0x80,0,0,48,3,18,4,2,0,0,0xBB,0x80,0,0x2B,0xF2,0,1,0xF4,3};
    valid=valid&&!std::memcmp(header,expected,sizeof expected)&&
        !std::memcmp(header+46,"(c)CRI",6)&&std::fseek(f,0,SEEK_END)==0&&std::ftell(f)==3240070;
    for(unsigned i=20;i<46;++i)if(header[i])valid=false;
#else
    const unsigned char expected[]={0x80,0,0,48,3,18,4,2,0,0,0xBB,0x80,0,7,0x53,0,1,0xF4,3};
    // samples=480000 (0x75300), stereo 48 kHz, ADX v3 non cifrato.
    valid=valid&&!std::memcmp(header,expected,sizeof expected)&&
        !std::memcmp(header+46,"(c)CRI",6)&&std::fseek(f,0,SEEK_END)==0&&std::ftell(f)==540070;
#endif
    std::fclose(f);return valid;
}
namespace title_demo_entry {
struct AudioSnapshot {
    int state=0, buffered=0, error=0, samples=0, rate=0;
};
inline AudioSnapshot audio_snapshot(ADX_TALK* handle){
    AudioSnapshot s{};
    if(handle){
        ADXCRS_Lock();
        s.state=ADXT_GetStat(handle);s.buffered=ADXT_GetNumSmplObuf(handle,0);
        s.error=ADXT_GetErrCode(handle);ADXT_GetTimeSfreq(handle,&s.samples,&s.rate);
        ADXCRS_Unlock();
    }
    return s;
}
inline int fail(int code,const char* why){
    char line[180];
    std::snprintf(line,sizeof line,"JET2_SYNTHETIC_TITLE_DEMO_ENTRY FAIL %d: %s",code,why);
    jet2_core_log(line);return code;
}
inline bool owners_gone(){
    return !g_lpActMan->GetAction(eACTID_MISSIONMANAGER)&&
        !g_lpActMan->GetAction(eACTID_MISSION)&&!g_lpActMan->GetAction(eACTID_PLAYDEMO)&&
        !g_lpActMan->GetAction(eACTID_DEMOCAMERA)&&!g_lpActMan->GetAction(eACTID_TITLESCREENHOST)&&
        !g_lpActMan->GetAction(eACTID_TITLESCREEN);
}
} // namespace title_demo_entry
#ifdef JET2_SYNTHETIC_TITLE_STORY
#ifndef JET2_SYNTHETIC_TITLE_MENU_INPUT
#error "Story gate requires original menu input and palette"
#endif
#include "title_story_oracle.hpp"
#endif

// Contratto: 0 soltanto dopo termine naturale della demo, owner morti,
// resource manager svuotato. Il caller rilascia poi i preload residui.
// In caso di errore NON liberare risorse raggiungibili dagli attori vivi.
inline int check_title_demo_entry(CActSequence* seq,CMissionManager* manager){
    using namespace title_demo_entry;
    if(!seq||!manager||manager->m_lpParent!=seq||
       (manager->execSwitchValue!=0x12&&manager->execSwitchValue!=0x13)||
       manager->titleFileLoaded||g_lpActMan->GetAction(eACTID_PLAYDEMO)||
       g_lpActMan->GetAction(eACTID_MISSION)||g_lpActMan->GetAction(eACTID_TITLESCREEN))
        return fail(61,"handoff owner");
    if(seq->m_NextMethod!=eSEQUENCE_SetMethodAfterTitle&&seq->m_NextMethod!=eSEQUENCE_WaitEndTitle)
        return fail(62,"handoff sequence");
    auto* title=static_cast<TitleFile*>(FileGet(eFILETYPE_TITLE,0,0,0));
    auto* file=static_cast<LoadedDemo*>(FileGet(eFILETYPE_TITLE,0,1,0));
    if(!title||!title->loaded||!title->models||!title->motions||title->modelCount!=7||
       !file||file->count!=1||file->missionCode!=0x5A||!file->entries||file->entries[0].frames!=JET2_TITLE_DEMO_TEST_DURATION||
       !file->entries[0].players[0]||file->entries[0].cameraCount!=1||!file->entries[0].cameras)
        return fail(63,"preloaded title owner");
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
    if(file->entries[0].cameras[0].frames!=jet2_title_visual::duration||
       !jet2_title_visual::valid_loaded(title))return fail(91,"visual title resources");
    jet2_title_visual::Observer visual;
#endif
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
    if(file->entries[0].cameras[0].frames!=jet2_title_menu_input::duration)return fail(94,"menu camera duration");
#ifdef JET2_SYNTHETIC_TITLE_STORY
    if(!jet2_title_story::fixture_ready())return fail(98,"story fixture marker");
    jet2_title_story::Selection selection;
#else
    jet2_title_menu_input::Observation menu;
#endif
#endif
    // La coda originale di TITLE residente deve riutilizzare i puntatori.
    auto** models=title->models;auto** motions=title->motions;
    auto* demoEntries=file->entries;auto* preset=demoEntries[0].players[0];
    auto* stage=static_cast<StageBin*>(FileGet(eFILETYPE_STAGE1,0x10000,0,0));
    auto* bin=static_cast<MissionBin*>(FileGet(eFILETYPE_MISSIONBIN,0x5A,0,0));
    if(!stage||!bin||bin->stageId!=0x10000||!stage->IsGroupLoaded(0)||!stage->IsGroupLoaded(1))
        return fail(64,"preloaded mission stage");
    auto* audio=static_cast<CTrtADXStreamManagerXbox*>(g_lpActMan->GetAction(eACTID_ADXSTREAMMANAGER));
    if(!audio||!audio->handles[0]||!audio->handles[1]||audio->musicState!=0||audio->currentSongId!=-1)return fail(65,"initial music not stopped");
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
    if(!jet2_title_replay::valid_preset(preset)||!jet2_title_replay::native_command(bin))return fail(86,"replay native fixture");
    jet2_title_replay::Observer replay;
#endif
    const auto firstTick=HostTicks();
    const auto firstCount=g_lpActMan->m_dwFrameCount;
    const auto firstFrame=HostFrameNumber();
    CPlayDemo* oldDemo=nullptr;
    CMission* oldMission=nullptr;
    bool seen2=false,seenMusicRequest=false,seenMusicReady=false,seenEntry=false,seenReadyCamera=false;
    bool seenSamples=false,seenTimerZero=false,seenTitleTick=false,seenStop=false;
    int previousSamples=-1;
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
    unsigned menuLiveTicks=0;
    int menuProgressSamples=0;
#endif
    unsigned lastTitleFrames=0,lastTimer=0;
#ifdef JET2_SYNTHETIC_TITLE_STORY
    bool seenDemoRetired=false;
#endif
    for(unsigned tick=0;tick<1200;++tick){
#if defined(JET2_SYNTHETIC_TITLE_VISUAL) || defined(JET2_SYNTHETIC_TITLE_MENU_INPUT)
        const auto beforeVisualFrame=HostFrameNumber();
        const auto beforeVisualSerial=Jet2StageCaptureSerial();
#endif
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
        const auto* traceTitle=static_cast<const CTitleScreen*>(g_lpActMan->GetAction(eACTID_TITLESCREEN));
        const bool tracing=traceTitle&&((!visual.visualMask&&((traceTitle->state==0&&traceTitle->stateFrames>=59)||
            (traceTitle->state==1&&traceTitle->animFrame<=5)))||(visual.visualMask==1&&
            ((traceTitle->state==1&&traceTitle->animFrame>=22)||traceTitle->state==2)));
        SGraphicsPerformanceCounters traceBefore{},traceAfter{};
        if(tracing)g_pMGameGLInterface->getPerfCounters(&traceBefore);
        Jet2TitleVisualTrace(tracing);
#endif
        g_lpActMan->RunFrame();
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
        Jet2TitleVisualTrace(false);
        if(tracing){
            g_pMGameGLInterface->getPerfCounters(&traceAfter);
            char detail[180];std::snprintf(detail,sizeof detail,
                "JET2_TITLE_TRACE PERF before=%u/%u after=%u/%u texSlot=%d",
                traceBefore.frameTriangleCnt,traceBefore.drawCallCount,traceAfter.frameTriangleCnt,traceAfter.drawCallCount,
                g_textureSlots.getTexIndex(jet2_title_visual::key));
            jet2_core_log(detail);
        }
#endif
        if(g_lpActMan->m_bFatal||HostTicks()-firstTick!=tick+1||
           g_lpActMan->m_dwFrameCount-firstCount!=tick+1)
            return fail(66,"scheduler/timebase");
        auto* mgr=static_cast<CMissionManager*>(g_lpActMan->GetAction(eACTID_MISSIONMANAGER));
        auto* demo=static_cast<CPlayDemo*>(g_lpActMan->GetAction(eACTID_PLAYDEMO));
        auto* mission=static_cast<CMission*>(g_lpActMan->GetAction(eACTID_MISSION));
        auto* camera=static_cast<CDemoCamera*>(g_lpActMan->GetAction(eACTID_DEMOCAMERA));
        auto* host=static_cast<CTitleScreenHost*>(g_lpActMan->GetAction(eACTID_TITLESCREENHOST));
        auto* screen=static_cast<CTitleScreen*>(g_lpActMan->GetAction(eACTID_TITLESCREEN));
        if(g_lpActMan->GetAction(eACTID_ACTSEQUENCE)!=seq||
           g_lpActMan->GetAction(eACTID_ADXSTREAMMANAGER)!=audio||
           (mgr&&mgr!=manager))
            return fail(67,"owner changed");
        // Il primo tick senza manager deve essere quello di uscita naturale.
        if(!mgr){
            if(!owners_gone()||!seen2||!seenMusicRequest||!seenMusicReady||!seenEntry||
#ifdef JET2_SYNTHETIC_TITLE_STORY
               !seenReadyCamera||!seenTitleTick||!seenSamples||seenTimerZero||!seenDemoRetired||!selection.complete()||
#else
               !seenReadyCamera||!seenTitleTick||!seenSamples||!seenTimerZero||
#endif
               (seq->m_NextMethod!=eSEQUENCE_WaitEndTitle&&seq->m_NextMethod!=eSEQUENCE_SwitchAfterTitle))
                return fail(68,"premature manager retirement");
            if(FileCheck(eFILETYPE_TITLE,0)||g_stageRegions.visuals||g_missionGeometry||g_graphSearch)
                return fail(69,"original owner release");
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
            if(!replay.complete())return fail(87,"replay not complete");
#endif
#ifdef JET2_SYNTHETIC_TITLE_STORY
            // Con chosen=1 il destructor non ferma la musica. Non liberare
            // le risorse demo: la sequenza originale New Game lo fa al 14.
            if(HostFrameNumber()==firstFrame||!FileCheck(eFILETYPE_MISSIONBIN,0x5A)||
               !FileCheck(eFILETYPE_MISSIONDAT,0x5A)||!FileCheck(eFILETYPE_STAGE1,0x10000)||!g_ResourceManager.m_lpFront)
                return fail(99,"selected demo resource ownership before sequence14");
            jet2_core_log("JET2_TITLE_STORY TITLE_RETIRED: real title/mission/camera/manager destructors, old resources left for sequence14");
            return jet2_title_story::after_title_retired(seq,selection);
#else
            // CTitleScreen::~ con chosen=0 chiama FadeOutMusic(0), non forzare lo stop.
            if(audio->musicState!=0||audio->currentSongId!=-1||
               audio_snapshot(audio->handles[0]).state!=0||audio_snapshot(audio->handles[1]).state!=0)
                return fail(70,"natural title audio stop");
            seenStop=true;
            // Solo ora, nessun attore usa i model sets/BIN. In title mode
            // il destructor di CMission lascia i nodi al resource manager.
            g_ResourceManager.FreeAllResources();
            if(g_ResourceManager.m_lpFront||FileCheck(eFILETYPE_MISSIONBIN,0x5A)||
               FileCheck(eFILETYPE_MISSIONDAT,0x5A)||FileCheck(eFILETYPE_STAGE1,0x10000))
                return fail(71,"resource manager release");
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
            if(!replay.freed())return fail(88,"replay resource release");
#endif
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
            if(!visual.complete()||!visual.freed())return fail(92,"visual title incomplete or texture not freed");
#endif
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
            if(!menu.complete()||!menu.pixels_complete())return fail(95,"menu input/material ownership/pixels incomplete");
            if(menuLiveTicks!=JET2_TITLE_DEMO_TEST_DURATION||menuProgressSamples<=0)return fail(80,"menu ADX not live for every demo tick");
            char detail[150];std::snprintf(detail,sizeof detail,
                "JET2_TITLE_MENU_AUDIO CONTINUOUS: ticks=%u rate=48000 samples=%d, original destructor stopped",menuLiveTicks,menuProgressSamples);
            jet2_core_log(detail);
#endif
            if(!seenStop||HostFrameNumber()==firstFrame)return fail(72,"no real frames");
            jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY RETIRED: timer zero, original title/mission/camera/manager destructors, ADX stopped");
            jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY RELEASE: original resource manager drained; residual preloads remain with caller");
            return 0;
#endif
        }
        if(seq->m_NextMethod!=eSEQUENCE_WaitEndTitle&&seq->m_NextMethod!=eSEQUENCE_SetMethodAfterTitle)
            return fail(73,"unexpected sequence");
        if(demo){
            if(demo->m_lpParent!=manager||demo->file!=file||!manager->titleFileLoaded||manager->execSwitchValue!=0x14||
               (oldDemo&&demo!=oldDemo))
                return fail(74,"real demo owner");
            if(!oldDemo){
                if(FileGet(eFILETYPE_TITLE,0,0,0)!=title||FileGet(eFILETYPE_TITLE,0,1,0)!=file||
                   title->models!=models||title->motions!=motions||file->entries!=demoEntries)
                    return fail(75,"resident title reallocation");
                oldDemo=demo;
                jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY DEMO: real CPlayDemo, resident title retained");
            }
        }
#ifdef JET2_SYNTHETIC_TITLE_STORY
        if(!demo&&mission){
            // Il manager padre vede ancora CPlayDemo nel tick di DeleteDemoWhenReady;
            // al tick dopo endTitleDemo elimina DM+missione. Il sibling resta vivo una volta.
            if(seenDemoRetired||!selection.chosen||mission!=oldMission||camera||host||screen||
               manager->execSwitchValue!=0x14||!manager->titleFileLoaded||!FileCheck(eFILETYPE_TITLE,0)||
               !FileCheck(eFILETYPE_MISSIONBIN,0x5A)||!FileCheck(eFILETYPE_STAGE1,0x10000))
                return fail(99,"unexpected selected demo retirement gap");
            seenDemoRetired=true;
            jet2_core_log("JET2_TITLE_STORY DEMO_RETIRED: one natural sibling mission tick before manager retirement");
        }
#endif
        if(mission){
#ifdef JET2_SYNTHETIC_TITLE_STORY
            if((!demo&&!seenDemoRetired)||mission->missionId!=0x5A||mission->m_lpParent!=manager||
#else
            if(!demo||mission->missionId!=0x5A||mission->m_lpParent!=manager||
#endif
               (oldMission&&mission!=oldMission))
                return fail(76,"actual mission identity");
            oldMission=mission;
            if(mission->setupProgress==2&&!seen2){
                if(mission->bin!=bin||mission->stageFile!=stage||mission->nextSwitcherFunction!=0xD||
                   !FileCheck(eFILETYPE_STAGE2,0x10000)||!FileCheck(eFILETYPE_MARKDEFAULT,0))
                    return fail(77,"actual setup2");
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
                if(!replay.setup2(bin))return fail(89,"replay resource registration");
#endif
                seen2=true;
                jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY SETUP2: mission 0x5A and stage 0x10000, wait original music");
            }
        }
#ifdef JET2_SYNTHETIC_TITLE_STORY
        // setMusic(30,0) avviene nello stesso Exec0 in cui chosen=1,
        // prima che Selection osservi il nuovo stato dopo RunFrame.
        if(selection.chosen){if(const auto* issue=selection.observe_cue(audio))return fail(100,issue);}
        else if(!(selection.sent&&screen&&screen->chosen))
        {
#endif
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
        if(seenMusicReady&&demo&&demo->timer>0&&audio->musicState!=2){
            const auto snap=audio->musicAdxType>=0&&audio->musicAdxType<=1?audio_snapshot(audio->handles[audio->musicAdxType]):AudioSnapshot{};
            char detail[220];std::snprintf(detail,sizeof detail,
                "JET2_TITLE_MENU_AUDIO MISMATCH: tick=%u timer=%u music=%d song=%d stat=%d samples=%d rate=%d buffered=%d error=%d",
                tick,demo->timer,audio->musicState,audio->currentSongId,snap.state,snap.samples,snap.rate,snap.buffered,snap.error);
            jet2_core_log(detail);return fail(80,"menu ADX ceased while timer positive");
        }

#endif
        if(audio->musicState==1||audio->musicState==2){
            if(!seen2||audio->currentSongId!=0||audio->musicAdxType<0||audio->musicAdxType>1||
               !audio->handles[audio->musicAdxType])
                return fail(78,"unexpected song");
            // Il solo state2 è prodotto dalla vera soglia di UpdateStreamStates;
            // i sample progress e lo stat del decoder sono conferme indipendenti.
            const auto snap=audio_snapshot(audio->handles[audio->musicAdxType]);
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
            if(snap.error||(audio->musicState==2&&(snap.state<=0||snap.state>=5))){
                char detail[220];std::snprintf(detail,sizeof detail,
                    "JET2_TITLE_MENU_AUDIO MISMATCH: tick=%u timer=%u music=%d song=%d stat=%d samples=%d rate=%d buffered=%d error=%d",
                    tick,demo?demo->timer:0,audio->musicState,audio->currentSongId,snap.state,snap.samples,snap.rate,snap.buffered,snap.error);
                jet2_core_log(detail);
            }
#endif
            if(snap.error)return fail(79,"ADX decode");
            if(!seenMusicRequest){
                seenMusicRequest=true;
                jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY ADX REQUEST: original setMusic(0,0)");
            }
            if(audio->musicState==2){
                if(snap.state<=0||snap.state>=5)return fail(80,"music state without live stream");
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
                if(demo&&demo->timer>0){++menuLiveTicks;if(snap.rate==48000&&snap.samples>menuProgressSamples)menuProgressSamples=snap.samples;}
#endif
                if(!seenMusicReady){
                    seenMusicReady=true;
                    char line[140];std::snprintf(line,sizeof line,"JET2_SYNTHETIC_TITLE_DEMO_ENTRY ADX READY: state2 stat=%d buffered=%d",snap.state,snap.buffered);
                    jet2_core_log(line);
                }
                if(snap.rate==48000&&snap.samples>0&&previousSamples>=0&&snap.samples>previousSamples)
                    seenSamples=true;
                if(snap.rate==48000)previousSamples=snap.samples;
            }
        }
#ifdef JET2_SYNTHETIC_TITLE_STORY
        } // Audio titolo fino alla vera selezione; poi cue30.
#endif
        if(demo&&demo->index==1){
            if(!seenEntry){
                if(!seen2||!seenMusicReady||!mission||mission->setupProgress!=3||
                   (mission->nextSwitcherFunction!=0xE&&mission->nextSwitcherFunction!=0xF)||
                   demo->waiting||demo->loading||demo->first||demo->timer!=JET2_TITLE_DEMO_TEST_DURATION||
                   !camera||camera->m_lpParent!=demo||camera->entries!=demoEntries[0].cameras||
                   !host||host->m_lpParent!=demo||!screen||screen->m_lpParent!=host||
                   screen->models!=models||screen->motions!=motions||screen->chosen||
                   g_lpActMan->GetGlobal((eGLOBAL)0xB)!=1||
                   g_lpActMan->GetGlobal(eGLOBAL_CHAPTER)!=0||g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34)!=90||
                   g_lpActMan->GetGlobal(eGLOBAL_KEYRECORD_BASE)!=reinterpret_cast<std::uintptr_t>(preset)||
                   !g_stageRegions.visuals||g_stageRegions.visuals!=stage->GetVisuals()||
                   !g_missionGeometry||!g_graphSearch||mission->resources||
                   !g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER))
                    return fail(81,"setup3/camera/title actor");
                seenEntry=true;lastTimer=JET2_TITLE_DEMO_TEST_DURATION;lastTitleFrames=screen->frameCount;
                jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY ACTORS: setup3, real CDemoCamera and CTitleScreenHost/CTitleScreen");
            } else {
                if(demo->timer>lastTimer)return fail(82,"timer increased");
                lastTimer=demo->timer;
                if(!lastTimer)seenTimerZero=true;
            }
        }
        if(seenEntry&&screen&&screen->frameCount>lastTitleFrames)seenTitleTick=true;
        if(seenEntry&&camera&&camera->ready){
            if(camera->pose.eye.x!=0.0f||camera->pose.eye.y!=3.0f||camera->pose.eye.z!=-6.0f||
               camera->pose.target.x!=0.0f||camera->pose.target.y!=0.0f||camera->pose.target.z!=0.0f||
               camera->pose.fov!=0x2000||camera->pose.roll!=0||stage->backdropFrames[0][0]<=0.0f)
                return fail(83,"native camera or CStage motion");
            if(!seenReadyCamera)
                jet2_core_log("JET2_SYNTHETIC_TITLE_DEMO_ENTRY CAMERA: real static pose, CStage motion tick");
            seenReadyCamera=true;
        }
#ifdef JET2_SYNTHETIC_TITLE_REPLAY
        if(const char* issue=replay.inspect(mission,preset))return fail(84,issue);
#else
        // Questa fixture non include comandi di spawn: il futuro CMD72
        // avrà un proprio gate, non sostituire la vera registrazione qui.
        for(unsigned id=eACTID_PLAYER_MIN;id<=eACTID_PLAYER_MAX;++id)
            if(g_lpActMan->GetAction(static_cast<eACTID>(id)))return fail(84,"unexpected player");
#endif
#ifdef JET2_SYNTHETIC_TITLE_VISUAL
        if(const char* issue=visual.inspect(screen,beforeVisualFrame,beforeVisualSerial))
            return fail(93,issue);
#endif
#ifdef JET2_SYNTHETIC_TITLE_MENU_INPUT
#ifdef JET2_SYNTHETIC_TITLE_STORY
        if(const char* issue=selection.inspect(screen,beforeVisualFrame,beforeVisualSerial,demo?demo->timer:0))return fail(96,issue);
        if(selection.chosen&&!selection.titleAudioVerified){
            if(!demo||menuLiveTicks!=JET2_TITLE_DEMO_TEST_DURATION-demo->timer||menuProgressSamples<=0)
                return fail(80,"title ADX not live through pre-selection ticks");
            selection.titleAudioVerified=true;
            char detail[150];std::snprintf(detail,sizeof detail,
                "JET2_TITLE_STORY TITLE_AUDIO: continuous ticks=%u rate=48000 samples=%d before New Game",menuLiveTicks,menuProgressSamples);
            jet2_core_log(detail);
        }
#else
        if(const char* issue=menu.inspect(screen))return fail(96,issue);
        if(const char* issue=menu.inspect_pixels(screen,beforeVisualFrame,beforeVisualSerial))return fail(97,issue);
#endif
#endif
        Sleep(1);
    }
    return fail(85,"timeout");
}

#undef JET2_TITLE_DEMO_TEST_DURATION
