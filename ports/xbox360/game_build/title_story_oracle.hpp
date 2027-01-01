// Osservatore della prima missione dopo la selezione New Game originale.
// Da chiamare dopo la distruzione naturale del manager demo. Nessuna
// scrittura degli stati, nessun FileQueue/FileFree manuale, nessun bypass.
#pragma once
// Inclusione dopo le definizioni di title_demo_entry::audio_snapshot/owners_gone.
#include "title_menu_input_oracle.hpp"
#include "JSRF/Files/FileManager.hpp"
#include "JSRF/Files/SaveData.hpp"
#ifdef JET2_SYNTHETIC_TITLE_LIVE
#include "title_live_story_oracle.hpp"
#endif
#ifdef JET2_SYNTHETIC_TITLE_RECONNECT
#include "title_reconnect_oracle.hpp"
#endif
namespace jet2_title_story {
constexpr UINT missionId=0x10001,stageId=0x10000,waitFlag=0x1B1;
inline bool fixture_ready(){
    const char expected[]="JET2_TITLE_STORY_FIXTURE_V1\n";
    char actual[sizeof expected]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_story.id","rb");if(!f)return false;
    bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::memcmp(actual,expected,sizeof(expected)-1)&&!std::ferror(f);
    std::fclose(f);return ok;
}
inline bool marks_match(){
    constexpr const char* press[]={"game:/fixture/Media/Mark/PRESS/JSRF_TEXS_1.JTX","game:/fixture/Media/Mark/PRESS/JSRF_TEXSx1.JTX"};
    constexpr const char* output[]={"game:/fixture/save/cache/Media/Mark/DEFAULT/JSRF_TEXS0.JTX","game:/fixture/save/cache/Media/Mark/DEFAULT/JSRF_TEXS1.JTX"};
    for(unsigned n=0;n<2;++n){
        FILE* a=std::fopen(press[n],"rb"),*b=std::fopen(output[n],"rb");
        bool ok=a&&b;unsigned char x[4096],y[4096];
        if(ok)for(unsigned i=0;i<0x100000/sizeof x;++i){
            if(std::fread(x,1,sizeof x,a)!=sizeof x||std::fread(y,1,sizeof y,b)!=sizeof y||std::memcmp(x,y,sizeof x)){ok=false;break;}
        }
        if(ok&&(std::fgetc(a)!=EOF||std::fgetc(b)!=EOF||std::ferror(a)||std::ferror(b)))ok=false;
        if(a)std::fclose(a);
        if(b)std::fclose(b);
        if(!ok)return false;
    }
    return true;
}
inline bool marks_loaded(){
    const int a=g_textureSlots.getTexIndex(0x102),b=g_textureSlots.getTexIndex(0x103);
    if(a<0||b<0||a==b||a>=g_textureCount||b>=g_textureCount||!g_textures||!g_textures[a]||!g_textures[b]||
       !FileCheck(eFILETYPE_MARKDEFAULT,0)||!g_lpActMan->GetGlobal(eGLOBAL_MARKDEFAULTLOADED))return false;
    D3DSURFACE_DESC da{},db{};D3DTexture_GetLevelDesc(g_textures[a],0,&da);D3DTexture_GetLevelDesc(g_textures[b],0,&db);
    auto owned=[](UINT key,int slot){
        if(slot<0||slot>=500||!g_textureSlots.slotUsed[slot])return false;
        unsigned found=0;
        for(const auto* n=g_textureSlots.buckets[key&0xFF];n;n=n->next){
            if(n->key==key){if(n->slot!=unsigned(slot)||n->refCount!=1)return false;++found;}
        }
        return found==1;
    };
    // Flags0x1000206 in LoadFixedKeyTextureSized produce Xbox format0xE = BC2.
    return da.Width==1024&&da.Height==1024&&db.Width==1024&&db.Height==1024&&
           da.Format==0xE&&db.Format==0xE&&da.Size==0x100000&&db.Size==0x100000&&
           owned(0x102,a)&&owned(0x103,b);
}
inline bool marks_free(){return !FileCheck(eFILETYPE_MARKDEFAULT,0)&&!g_lpActMan->GetGlobal(eGLOBAL_MARKDEFAULTLOADED)&&g_textureSlots.getTexIndex(0x102)<0&&g_textureSlots.getTexIndex(0x103)<0;}
inline unsigned registered(eFILETYPE type,UINT id){
    unsigned n=0;for(auto* r=g_ResourceManager.m_lpFront;r;r=r->lpNext)if(r->resType==type&&r->dwResId==id)++n;return n;
}
inline bool flags_set(){return g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_MISSION,waitFlag)!=0;}
inline int fail(const char* issue){char line[200];std::snprintf(line,sizeof line,"JET2_TITLE_STORY FAIL: %s",issue);jet2_core_log(line);return 110;}
// Prima fase: riusa l'oracolo menu (9 osservazioni e materiale reale)
// ma, a roundtrip terminato, invia un ulteriore Start al confine XAM.
struct Selection {
    jet2_title_menu_input::Observation menu;
    bool sent=false,primed=false,chosen=false,released=false,cueSample=false,titleAudioVerified=false;
    int cuePrevious=-1;
    unsigned selectionTimer=0;
    const char* observe_cue(CTrtADXStreamManagerXbox* audio){
        if(!chosen)return nullptr;
        if(!audio||audio->musicAdxType<0||audio->musicAdxType>1||!audio->handles[audio->musicAdxType])return "selected ADX owner invalid";
        const auto snap=title_demo_entry::audio_snapshot(audio->handles[audio->musicAdxType]);
        if(snap.error)return "selected ADX decode error";
        if(audio->musicState==0)return audio->currentSongId==-1&&cueSample?nullptr:"selected ADX stopped before sample progress";
        if((audio->musicState!=1&&audio->musicState!=2)||audio->currentSongId!=0x1E)return "unexpected song in New Game fixture";
        if(audio->musicState==2&&snap.state>0&&snap.state<5&&snap.rate==48000&&snap.samples>0&&cuePrevious>=0&&snap.samples>cuePrevious&&!cueSample){
            cueSample=true;
            char line[150];std::snprintf(line,sizeof line,"JET2_TITLE_STORY ADX SAMPLE: request30 rate=%d samples=%d stat=%d previous=%d",snap.rate,snap.samples,snap.state,cuePrevious);
            jet2_core_log(line);
        }
        if(audio->musicState==2&&snap.rate==48000)cuePrevious=snap.samples;
        return nullptr;
    }
    const char* inspect(CTitleScreen* screen,unsigned long beforeFrame,std::uint64_t beforeSerial,unsigned demoTimer){
        if(!sent){
            if(const auto* issue=menu.inspect(screen))return issue;
            if(const auto* issue=menu.inspect_pixels(screen,beforeFrame,beforeSerial))return issue;
            if(menu.finished){
                if(!screen||screen->state!=4||screen->menuCursor!=0||demoTimer<=60||!TitleMenuPadSet(1))return "new game pad send before natural demo end";
                sent=true;
            }
            return nullptr;
        }
        const auto& input=g_inputs[JET2_TITLE_PAD_PORT];
        const auto& pad=g_lpMusashi->controllers[JET2_TITLE_PAD_PORT];
        const auto* rawA=reinterpret_cast<const unsigned char*>(&pad.buttonsA);
        const auto* rawC=reinterpret_cast<const unsigned char*>(&pad.buttonsC);
        const unsigned packet=TitleMenuPadPacket(),buttons=TitleMenuPadButtons();
        if(!primed){
            if(!screen||screen!=menu.owner||screen->state!=4||screen->chosen||screen->menuCursor!=0||
               screen->frameCount!=menu.lastFrame+1||input.pressedButtonMask||input.heldButtonMask||input.releasedButtonMask||
               input.downButtonMask||input.armedButtonMask!=0xFFFFFFFFu||packet!=9||buttons!=0x10||rawA[0]||rawC[0]||pad.hat!=-1||
               TitleMenuPadReads()<=menu.lastReads||!TitleMenuPadSet(0))return "new game primed native Start, tracker neutral";
            primed=true;jet2_core_log("JET2_TITLE_STORY PRIME: frame=71 packet=9 boundary=16 trackerStart=0 armed=4294967295");
            return nullptr;
        }
        if(!chosen){
            auto* audio=static_cast<CTrtADXStreamManagerXbox*>(g_lpActMan->GetAction(eACTID_ADXSTREAMMANAGER));
            if(!screen||screen!=menu.owner||screen->state!=7||!screen->chosen||screen->menuCursor!=0||
               screen->frameCount!=menu.lastFrame+2||input.pressedButtonMask!=1||input.heldButtonMask!=1||
               input.downButtonMask!=1||input.armedButtonMask!=0xFFFFFFFFu||packet!=10||buttons||rawA[0]||rawC[0]!=0x80||pad.hat!=-1||
               g_inputs[JET2_TITLE_PAD_PORT].releasedButtonMask!=0||g_lpActMan->GetGlobal(eGLOBAL_TITLEMENUSELECTION)!=0||
               g_lpActMan->GetGlobal(eGLOBAL_NEXTSEQUENCEMETHOD)!=eSEQUENCE_PrepareHandleTitleMenuSelection||
               !audio||audio->currentSongId!=0x1E||(audio->musicState!=1&&audio->musicState!=2)||
               g_activeController!=JET2_TITLE_PAD_PORT||demoTimer<=60)return "original New Game selection/Start edge";
            chosen=true;selectionTimer=demoTimer;
#ifdef JET2_SYNTHETIC_TITLE_LIVE
            jet2_core_log("JET2_TITLE_LIVE SELECT_PHYSICAL: port=2 original New Game selection");
#elif defined(JET2_SYNTHETIC_TITLE_RECONNECT)
            jet2_core_log("JET2_RECONNECT SELECT_PHYSICAL: port=2 original New Game selection");
#endif
            char line[190];std::snprintf(line,sizeof line,
                "JET2_TITLE_STORY SELECT: native Start, state7 chosen=1, global New Game, silent ADX request30 frame=%u timer=%u",screen->frameCount,selectionTimer);
            jet2_core_log(line);
            jet2_core_log("JET2_TITLE_STORY SELECT_RAW: frame=72 packet=10 boundary=0 trackerStart=128 armed=4294967295");
            return observe_cue(audio);
        }
        if(!released){
            if(!screen||screen!=menu.owner||screen->frameCount!=menu.lastFrame+3||screen->state!=7||!screen->chosen||
               input.pressedButtonMask||input.heldButtonMask||input.downButtonMask||input.releasedButtonMask!=1||
               packet!=10||buttons||rawA[0]||rawC[0]||pad.hat!=-1||input.armedButtonMask!=0xFFFFFFFFu)
                return "original New Game Start release";
            released=true;jet2_core_log("JET2_TITLE_STORY SELECT_RELEASE: frame=73 packet=10 boundary=0 trackerStart=0 release=1");
        }
        if(screen&&(screen!=menu.owner||!screen->chosen||(screen->state!=7&&screen->state!=9)||g_inputs[JET2_TITLE_PAD_PORT].heldButtonMask))
            return "original selected title fade";
        return nullptr;
    }
    bool complete()const{return sent&&primed&&chosen&&released&&titleAudioVerified&&selectionTimer>60&&menu.complete()&&menu.pixels_complete();}
};
// Presupposto: il vero CTitleScreen ha già scelto NEWGAME (state7); la
// prova del pad e la distruzione del manager demo precedono questa funzione.
inline int after_title_retired(CActSequence* seq,Selection& selection){
    if(!selection.chosen||!seq||!fixture_ready()||!title_demo_entry::owners_gone()||
       g_lpActMan->GetGlobal(eGLOBAL_NEXTSEQUENCEMETHOD)!=eSEQUENCE_PrepareHandleTitleMenuSelection||
       g_lpActMan->GetGlobal(eGLOBAL_TITLEMENUSELECTION)!=0||
       seq->m_NextMethod!=eSEQUENCE_WaitEndTitle)return fail("title selection/retired owner at original sequence12");
    auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
    if(!fm)return fail("file manager missing");
#ifdef JET2_SYNTHETIC_TITLE_LIVE
    bool seenReset=false,seenPress=false,seen2=false,seen3=false,seenGone=false,seenManagerGone=false;
    if(!jet2_title_live::fixture_ready())return fail("live fixture marker");
    jet2_title_live::Observation live;
    unsigned goneTick=0;CMissionManager* owner=nullptr;CMission* missionOwner=nullptr;
#else
    bool seenReset=false,seenPress=false,seen2=false,seen3=false,seenWait=false,seenExit=false,seenExit100=false,seenGone=false,seenManagerGone=false;
    unsigned waitTicks=0,goneTick=0;CMissionManager* owner=nullptr;CMission* missionOwner=nullptr;
#ifdef JET2_SYNTHETIC_TITLE_RECONNECT
    if(!jet2_title_reconnect::fixture_ready())return fail("reconnect fixture marker");
    jet2_title_reconnect::Observation reconnect;
#endif
#endif
    auto* audio=static_cast<CTrtADXStreamManagerXbox*>(g_lpActMan->GetAction(eACTID_ADXSTREAMMANAGER));
    // La richiesta 0x1E va osservata al tick di selezione; il silenzio
    // diagnostico è finito, ma deve avere campioni in avanzamento prima della fine del test.
    if(!audio)return fail("audio owner missing");
    unsigned long first=HostTicks();const auto count=g_lpActMan->m_dwFrameCount;
    unsigned previous=~0u;
    for(unsigned i=0;i<1800;++i){
#ifdef JET2_SYNTHETIC_TITLE_LIVE
        live.before();
#endif
        g_lpActMan->RunFrame();
#ifdef JET2_SYNTHETIC_TITLE_LIVE
        live.after();
#endif
        if(g_lpActMan->m_bFatal||HostTicks()-first!=i+1||g_lpActMan->m_dwFrameCount-count!=i+1||
           g_lpActMan->GetAction(eACTID_ACTSEQUENCE)!=seq||g_lpActMan->GetAction(eACTID_FILEMANAGER)!=fm||
           g_lpActMan->GetAction(eACTID_ADXSTREAMMANAGER)!=audio||g_lpActMan->GetAction(eACTID_TITLESCREEN)||
           g_lpActMan->GetAction(eACTID_PLAYDEMO))return fail("original scheduler/owner");
        if(const auto* issue=selection.observe_cue(audio))return fail(issue);
#ifndef JET2_SYNTHETIC_TITLE_LIVE
        // Solo WAIT→EXIT: nessuno script crea un personaggio o CPlayerInput.
        // Le funzioni FindPressed/Unplugged non dereferenziano controller4
        // senza quei proprietari; il futuro gate live deve verificarlo a parte.
        for(unsigned id=eACTID_PLAYER_MIN;id<=eACTID_PLAYER_MAX;++id)
            if(g_lpActMan->GetAction(static_cast<eACTID>(id)))return fail("unexpected story player");
        for(unsigned id=eACTID_PLAYERINPUT_MIN;id<=eACTID_PLAYERINPUT_MAX;++id)
            if(g_lpActMan->GetAction(static_cast<eACTID>(id)))return fail("unexpected story player input");
#endif
        unsigned state=seq->m_NextMethod;
        if(state!=previous){char line[90];std::snprintf(line,sizeof line,"JET2_TITLE_STORY SEQUENCE state=%u tick=%u",state,i+1);jet2_core_log(line);previous=state;}
        auto* mgr=static_cast<CMissionManager*>(g_lpActMan->GetAction(eACTID_MISSIONMANAGER));
        auto* m=static_cast<CMission*>(g_lpActMan->GetAction(eACTID_MISSION));
        if(state==eSEQUENCE_LoadMarks&&!seenReset){
            if(g_SaveData.GetReturnChapterNo()!=1||g_lpActMan->GetGlobal(eGLOBAL_CHAPTER)!=1||
               g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34)!=1||g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1)!=6||
               g_lpActMan->GetGlobal((eGLOBAL)0xB)!=0||flags_set()||mgr||m||!marks_free()||
               g_ResourceManager.m_lpFront||FileCheck(eFILETYPE_TITLE,0)||FileCheck(eFILETYPE_MISSIONBIN,0x5A)||
               FileCheck(eFILETYPE_MISSIONDAT,0x5A)||FileCheck(eFILETYPE_STAGE1,stageId)||g_stageRegions.visuals||g_missionGeometry||g_graphSearch)
                return fail("original New Game reset/old resource release");
            seenReset=true;jet2_core_log("JET2_TITLE_STORY RESET: original New Game chapter1 mission01, old demo resources retired");
        }
        if(state==eSEQUENCE_StartHandleTitleMenuSelection&&!seenPress){
            auto* tag=static_cast<TagImageFile*>(FileGet(eFILETYPE_MARKPRESSORTEX,0,0,0));
            if(!seenReset||!tag||!tag->done||tag->file||tag->multiplayer||fm->returnChapterNo!=1||fm->tagFallbackUsed||!marks_match())return fail("chapter1 mark cache overwrite");
            seenPress=true;jet2_core_log("JET2_TITLE_STORY PRESS: chapter1 exact two new 1 MiB BC2 cache files, no fallback");
        }
        if(mgr){if(!seenPress||mgr->m_lpParent!=seq||mgr->titleFileLoaded||(owner&&owner!=mgr))return fail("new manager identity");owner=mgr;}
        if(m){
            if(!mgr||m->m_lpParent!=mgr||m->chapter!=1||m->idDigits34!=1||m->missionId!=missionId||(missionOwner&&missionOwner!=m))return fail("new mission identity");
            missionOwner=m;
            if(m->setupProgress==2&&!seen2){
                if(m->nextSwitcherFunction!=0xD||!m->bin||m->bin->stageId!=stageId||!m->stageFile||!FileCheck(eFILETYPE_MISSIONBIN,missionId)||
                   !FileCheck(eFILETYPE_MISSIONDAT,missionId)||!FileCheck(eFILETYPE_STAGE1,stageId)||!FileCheck(eFILETYPE_STAGE2,stageId)||!marks_loaded()||
                   registered(eFILETYPE_MISSIONBIN,missionId)!=1||registered(eFILETYPE_MISSIONDAT,missionId)!=1||registered(eFILETYPE_STAGE1,stageId)!=1)
                    return fail("actual setup2 and resource registration");
#ifdef JET2_SYNTHETIC_TITLE_LIVE
                if(!jet2_title_live::native_command(m))return fail("native live mission script/flags");
#else
                const auto* wait=static_cast<const Cmd*>(m->bin->nonblockingCmds.offset.p);
                const auto* block=static_cast<const Cmd*>(m->bin->blockingCmds.offset.p);
                const auto* exit=static_cast<const MissionExit*>(m->bin->missionExits.offset.p);
                if(!wait||!block||!exit||m->bin->nonblockingCmds.count!=1||m->bin->blockingCmds.count!=1||m->bin->missionExits.count!=1||
                   wait->header.opcode!=CMD_WAIT||wait->args[0].i!=1||block->header.opcode!=CMD_EXITMISSION||block->args[0].i!=0||exit->opcode!=254)return fail("native story command tables");
#endif
                #ifdef JET2_SYNTHETIC_TITLE_RECONNECT
                if(!jet2_title_reconnect::commands(m))return fail("reconnect EF/resource");
#endif
                seen2=true;jet2_core_log("JET2_TITLE_STORY SETUP2: original mission BIN/DAT and stage groups, fixed chapter1 texture keys");
            }
            if(m->setupProgress==3&&!seen3){
                if(!seen2||mgr->execSwitchValue!=7||!g_stageRegions.visuals||!g_missionGeometry||!g_graphSearch||!g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER)||
                   !marks_loaded())return fail("actual setup3");
                seen3=true;jet2_core_log("JET2_TITLE_STORY SETUP3: real stage, geometry, route graph and object manager");
            }
#ifdef JET2_SYNTHETIC_TITLE_LIVE
            if(seen3){if(const auto* issue=live.inspect(m,i+1))return fail(issue);}
#else
            #ifdef JET2_SYNTHETIC_TITLE_RECONNECT
            if(seen3){if(const auto* issue=reconnect.inspect(m,i+1))return fail(issue);}
#endif
            if(m->pendingWaitCmd&&!seenWait){
                if(!seen3||flags_set()||m->pendingWaitFrames!=60||m->pendingWaitCmd->header.opcode!=CMD_WAIT||m->nextSwitcherFunction!=0xF)return fail("original wait start");
                seenWait=true;char line[100];std::snprintf(line,sizeof line,"JET2_TITLE_STORY WAIT: original CMD87 60 ticks tick=%u",i+1);jet2_core_log(line);
            }else if(seenWait&&!seenExit){
                ++waitTicks;
                if(waitTicks<60){if(flags_set()||!m->pendingWaitCmd||m->pendingWaitFrames!=60-int(waitTicks)||m->nextSwitcherFunction!=0xF)return fail("wait chronology");}
                else if(waitTicks==60){
                    if(!flags_set()||m->pendingWaitCmd||m->nextSwitcherFunction!=0x63||!m->currentBlockingCmd||m->currentBlockingCmd->header.opcode!=CMD_EXITMISSION)return fail("original blocking exit dispatch");
                    seenExit=true;char line[140];std::snprintf(line,sizeof line,"JET2_TITLE_STORY EXIT: exact 60 ticks, CMD230 dispatched Exit254 state99 tick=%u",i+1);jet2_core_log(line);
                }else return fail("wait overstayed");
            }
            if(seenExit&&m->nextSwitcherFunction==100&&!seenExit100){seenExit100=true;char line[100];std::snprintf(line,sizeof line,"JET2_TITLE_STORY EXIT100: original StartQuitExit tick=%u",i+1);jet2_core_log(line);}
#endif
        }else if(missionOwner&&!seenGone){
#ifdef JET2_SYNTHETIC_TITLE_LIVE
            if(!live.complete()||i+1!=live.exit100Tick+1||g_lpActMan->GetGlobal(eGLOBAL_NEXTMISSIONDIGITS34)!=0xFFFFFFFF||g_stageRegions.visuals||g_missionGeometry||g_graphSearch||
#else
            if(!seenExit100||g_lpActMan->GetGlobal(eGLOBAL_NEXTMISSIONDIGITS34)!=0xFFFFFFFF||g_stageRegions.visuals||g_missionGeometry||g_graphSearch||
#endif
               FileCheck(eFILETYPE_MISSIONBIN,missionId)||FileCheck(eFILETYPE_MISSIONDAT,missionId)||FileCheck(eFILETYPE_STAGE1,stageId))return fail("original mission destructor");
            seenGone=true;goneTick=i+1;char line[140];std::snprintf(line,sizeof line,"JET2_TITLE_STORY MISSION_RETIRED: original EndQuitExit and resource release tick=%u",i+1);jet2_core_log(line);
        }
        if(seenGone&&!seenManagerGone&&!mgr){
            if(state!=eSEQUENCE_WaitEndStoryOrVsMission||i+1!=goneTick+1)return fail("original story manager retirement tick");
            seenManagerGone=true;char line[110];std::snprintf(line,sizeof line,"JET2_TITLE_STORY MANAGER_RETIRED: next original tick=%u",i+1);jet2_core_log(line);
        }
        if(state==eSEQUENCE_Init){
#ifdef JET2_SYNTHETIC_TITLE_LIVE
            if(!seenGone||!seenManagerGone||!live.complete()||mgr||m||g_ResourceManager.m_lpFront||!marks_free()||!marks_match()||IsReadPending())return fail("original live story return/cleanup");
#else
            if(!seenGone||!seenManagerGone||!seenExit100||waitTicks!=60||mgr||m||g_ResourceManager.m_lpFront||!marks_free()||!marks_match()||IsReadPending())return fail("original story return/cleanup");
#endif
            #ifdef JET2_SYNTHETIC_TITLE_RECONNECT
            if(!reconnect.complete()||FileCheck(eFILETYPE_SPRNORM,0))return fail("reconnect final owner cleanup");
            jet2_core_log("JET2_RECONNECT PASS: original physical2 disconnect/message/reconnect/fresh Start and mission resume");
#endif
            if(!selection.cueSample)return fail("selected cue never advanced decoded samples");
            jet2_core_log("JET2_TITLE_STORY ADX RESULT: decoded selected silent cue advanced");
#ifdef JET2_SYNTHETIC_TITLE_LIVE
            jet2_core_log("JET2_TITLE_LIVE PASS: original New Game, physical2/logical4, real player physics/camera, clean quit and Init");
#else
            jet2_core_log("JET2_TITLE_STORY PASS: original new game, chapter1 load, timed script, quit, resource release and return to Init");
#endif
            return 0;
        }
        Sleep(1);
    }
    return fail("timeout");
}
}
