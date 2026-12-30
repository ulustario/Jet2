// Gate deterministico stock: funzioni e strutture estratte dallo staging
// effettivo; i soli confini esterni (mission/music/action registry) sono
// fixture di esito, non provider del gioco e non misure FPS.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <map>
#include <vector>
#include "Xbox360Demo.hpp"
using UINT=std::uint32_t;using DWORD=std::uint32_t;using WORD=std::uint16_t;
using BYTE=std::uint8_t;using BOOL=int;
constexpr BOOL TRUE=1,FALSE=0;
struct D3DVECTOR{float x,y,z;};
#include "stock_replay_types.inc"
static_assert(sizeof(InputRecord)==8);
#ifndef JET2_REPLAY_HOST
static_assert(sizeof(void*)==4 && __BYTE_ORDER__==__ORDER_BIG_ENDIAN__,"gate PPC32 BE");
#endif
struct PlayerStart{unsigned identity;}; // solo indirizzi distinti, mai dereferenziati dalla demo
struct FixtureActMan;
static FixtureActMan* g_lpActMan;
struct CActBase{
    eACTID id;
    CActBase* m_lpChild=nullptr;
    bool deleted=false;
    CActBase(CActBase*,eACTID,eACTFLAG);
    virtual ~CActBase()=default;
    virtual void Exec0Default(){}
    void SetDelete(CActBase*);
    void SetDeleteChild(CActBase*);
};
struct CDrawBase:CActBase{using CActBase::CActBase;};
#include "stock_replay_demo_classes.inc"
struct CEndingPicturesParent:CActBase{using CActBase::CActBase;};
struct CTitleScreenHost:CActBase{using CActBase::CActBase;};
struct CPlayer:CActBase{
    using CActBase::CActBase;
    void UseDefaultStats(BOOL){assert(false&&"Il player completo non fa parte di questo gate");}
};
struct CPlayerInput:CActBase{
    InputRecord lastInput{};
    BOOL skipInput=FALSE,atRecordStart=TRUE;
    UINT recordFramesLeft=0;
    InputRecord* record=nullptr;
    UINT state=1,stickAngle=0,buttonMask=0;
    float stickMagnitude=0;
    eACTID childActID=eACTID_NOTINDEXED;
    CPlayerInput():CActBase(nullptr,eACTID_NOTINDEXED,eACTFLAG_NONE){}
    void ReplayTick();
};

struct FixtureActMan{
    UINT globals[512]{};
    std::map<eACTID,CActBase*> actions;
    std::vector<CActBase*> owned;
    UINT tick=0,m_dwFrameCount=0,m_dwAnimFrame=0;
    BOOL m_bCoveredPause=FALSE,m_bEvent=FALSE,m_bFreezeCam=FALSE,m_bUncoveredPause=FALSE;
    BOOL m_bCoveredPauseNextFrame=FALSE,m_bNoCoveredPauseNextFrame=FALSE;
    BOOL m_bEventNextFrame=FALSE,m_bNoEventNextFrame=FALSE;
    BOOL m_bFreezeCamNextFrame=FALSE,m_bNoFreezeCamNextFrame=FALSE;
    BOOL m_bUncoveredPauseNextFrame=FALSE,m_bNoUncoveredPauseNextFrame=FALSE;
    BOOL m_bSkipDraw=FALSE;
    UINT reads=0,execs=0,diagnosticTicks=0,disarms=0,missionCreate=0,setupInitial=0,setupRepeat=0;
    UINT musicCalls=0,musicId=0xffffffff,cameras=0,title=0,ending=0,fade=0;
    UINT missionDelete=0,cameraDelete=0,slotsDelete=0,selfDelete=0,childDelete=0,replayDelete=0;
    LoadedDemo* file=nullptr;
    UINT GetGlobal(eGLOBAL id){assert(unsigned(id)<512);return globals[unsigned(id)];}
    void SetGlobal(eGLOBAL id,DWORD value){assert(unsigned(id)<512);globals[unsigned(id)]=value;}
    CActBase* GetAction(eACTID id){
        auto it=actions.find(id);return it!=actions.end()&&!it->second->deleted?it->second:nullptr;
    }
    void ActionExec(){
        ++execs;
        if(auto* demo=GetAction(eACTID_PLAYDEMO))demo->Exec0Default();
        // La decisione di saltare il disegno non modifica i contatori.
        // Nessun rendering viene simulato da questo gate.
        m_bSkipDraw=(tick%3==0);
    }
    void LogicTick();
    ~FixtureActMan(){for(auto* p:owned)delete p;}
};
CActBase::CActBase(CActBase*,eACTID action,eACTFLAG):id(action){
    if(action==eACTID_NOTINDEXED)return;
    g_lpActMan->actions[action]=this;
    switch(action){
    case eACTID_MISSION:case eACTID_PLAYERSLOTS:
        g_lpActMan->owned.push_back(this);break;
    case eACTID_DEMOCAMERA:
        ++g_lpActMan->cameras;g_lpActMan->owned.push_back(this);break;
    case eACTID_TITLESCREENHOST:
        ++g_lpActMan->title;g_lpActMan->owned.push_back(this);break;
    case eACTID_ENDINGPICTURESPARENT:
        ++g_lpActMan->ending;g_lpActMan->owned.push_back(this);break;
    default:break;
    }
}
void CActBase::SetDelete(CActBase* act){
    assert(act==this&&!act->deleted);act->deleted=true;
    switch(act->id){
    case eACTID_MISSION:++g_lpActMan->missionDelete;break;
    case eACTID_DEMOCAMERA:++g_lpActMan->cameraDelete;break;
    case eACTID_PLAYERSLOTS:++g_lpActMan->slotsDelete;break;
    case eACTID_PLAYDEMO:++g_lpActMan->selfDelete;break;
    case eACTID_NOTINDEXED:++g_lpActMan->replayDelete;break;
    default:assert(false);
    }
}
void CActBase::SetDeleteChild(CActBase* child){assert(!child);++g_lpActMan->childDelete;}
static void readInput(){++g_lpActMan->reads;}
static void DisarmButtons(){++g_lpActMan->disarms;}
// Controlla la posizione/chiamata del nuovo hook nello staging. Il vero
// contatore atomico è provato a parte nel gate preinit clock.
static void HostStockLogicTick(){++g_lpActMan->diagnosticTicks;assert(g_lpActMan->diagnosticTicks==g_lpActMan->execs);}
static void* FileGet(eFILETYPE type,int a,int b,int c){
    assert(type==(g_lpActMan->GetGlobal(eGLOBAL_ISENDING)?eFILETYPE_ENDING:eFILETYPE_TITLE));
    assert(a==0&&b==1&&c==0&&g_lpActMan->file);
    return g_lpActMan->file;
}
static void MissionCreate(UINT chapter,UINT mission,BOOL loadOnly){
    assert(chapter==5&&mission==42&&!loadOnly);
    ++g_lpActMan->missionCreate;
    new CActBase(nullptr,eACTID_MISSION,eACTFLAG_NONE);
}
static BOOL IsMissionLoaded(){return g_lpActMan->tick>=3;}
static BOOL setupMssnFromBin(BOOL loadBin){
    if(loadBin)++g_lpActMan->setupRepeat;else ++g_lpActMan->setupInitial;
    return TRUE;
}
static void setMusic(int id,UINT fadeFrames){
    assert(!fadeFrames&&id==(g_lpActMan->GetGlobal(eGLOBAL_ISENDING)?0x1b:0));
    ++g_lpActMan->musicCalls;g_lpActMan->musicId=UINT(id);
}
static UINT GetMusicState(){return g_lpActMan->tick>=5?2:1;}
static void SetFadeEndColour(DWORD colour,float step){
    assert(colour==0xff000000&&step==1/60.f);
    ++g_lpActMan->fade;
}
#include "stock_replay_original.inc"

struct Trace{
    std::uint64_t hash=14695981039346656037ULL;
    void word(std::uint32_t v){
        // Canonico LE per confronti host/PowerPC. Escludere puntatori,
        // padding, timestamp, contatori GPU e stato cosmetico.
        for(unsigned n=0;n<4;++n){hash^=std::uint8_t(v>>(8*n));hash*=1099511628211ULL;}
    }
    template<class... T>void fields(T... values){(word(static_cast<std::uint32_t>(values)),...);}
};
static std::uint32_t floatBits(float v){std::uint32_t u;std::memcpy(&u,&v,sizeof u);return u;}
static void flags(FixtureActMan& act,UINT tick){
    // Richieste nel frame precedente: la coppia on/off verifica ordine
    // originale e DisarmButtons per ogni transizione, non solo il valore finale.
    if(tick==2)act.m_bCoveredPauseNextFrame=act.m_bNoCoveredPauseNextFrame=TRUE;
    if(tick==4)act.m_bEventNextFrame=TRUE;
    if(tick==5)act.m_bNoEventNextFrame=TRUE;
    if(tick==7)act.m_bFreezeCamNextFrame=TRUE;
    if(tick==8)act.m_bNoFreezeCamNextFrame=TRUE;
    if(tick==11)act.m_bUncoveredPauseNextFrame=TRUE;
    if(tick==12)act.m_bNoUncoveredPauseNextFrame=TRUE;
}
static std::uint64_t runDemo(bool ending){
    FixtureActMan act;g_lpActMan=&act;
    PlayerStart players[8]{};
    DemoEntry entries[2]{};
    DemoCamEntry cameras[2]{};
    entries[0].frames=3;entries[1].frames=65;
    for(unsigned e=0;e<2;++e){
        cameras[e].frames=entries[e].frames;
        cameras[e].mode=4;
        entries[e].cameras=&cameras[e];entries[e].cameraCount=1;
        for(unsigned p=0;p<4;++p)entries[e].players[p]=&players[e*4+p];
    }
    LoadedDemo demoFile{};
    demoFile.count=2;demoFile.missionCode=0x052a;
    demoFile.charIds[0]=1;demoFile.charIds[1]=5;demoFile.charIds[2]=7;demoFile.charIds[3]=24;
    demoFile.entries=entries;
    act.file=&demoFile;
    act.SetGlobal(eGLOBAL_ISENDING,ending);
    for(unsigned i=0;i<4;++i)act.SetGlobal(eGLOBAL(eGLOBAL_CHARID_P1+i),9+i);
    new CActBase(nullptr,eACTID_PLAYERSLOTS,eACTFLAG_NONE);
    CPlayDemo demo(nullptr,eACTID_PLAYDEMO,eACTFLAG_NONE,0);
    assert(act.GetGlobal(eGLOBAL_CHAPTER)==5&&act.GetGlobal(eGLOBAL_MISSIONDIGITS34)==42);
    assert(demo.index==0&&demo.timer==0&&demo.first&&demo.loading&&demo.waiting&&demo.faded==ending);
    const UINT expectedChars[4]={ending?9u:0u,ending?10u:4u,ending?11u:6u,ending?12u:23u};
    for(unsigned i=0;i<4;++i)assert(act.GetGlobal(eGLOBAL(eGLOBAL_CHARID_P1+i))==expectedChars[i]);
    Trace trace;
    for(UINT tick=1;tick<=76;++tick){
        act.tick=tick;flags(act,tick);
        act.LogicTick();
        assert(act.m_dwFrameCount==tick&&act.m_dwAnimFrame==tick&&act.reads==tick&&act.execs==tick&&act.diagnosticTicks==tick);
        assert(!act.m_bCoveredPause&&act.m_bEvent==(tick==4)&&act.m_bFreezeCam==(tick==7)&&act.m_bUncoveredPause==(tick==11));
        assert(act.disarms==2u*(tick>=2)+unsigned(tick>=4)+unsigned(tick>=5)+unsigned(tick>=7)+unsigned(tick>=8)+unsigned(tick>=11)+unsigned(tick>=12));
        assert(!act.m_bCoveredPauseNextFrame&&!act.m_bNoCoveredPauseNextFrame&&!act.m_bEventNextFrame&&!act.m_bNoEventNextFrame&&
               !act.m_bFreezeCamNextFrame&&!act.m_bNoFreezeCamNextFrame&&!act.m_bUncoveredPauseNextFrame&&!act.m_bNoUncoveredPauseNextFrame);
        assert(demo.loading==(tick<3)&&demo.waiting==(tick<5));
        assert(demo.index==(tick>=10?2u:tick>=6?1u:0u));
        UINT timer=tick>=10&&tick<=75?75-tick:tick>=6&&tick<=9?9-tick:0;
        assert(demo.timer==timer&&demo.first==(tick<6));
        assert(demo.faded==(ending||tick>=15));
        assert(act.missionCreate==1+UINT(tick>=10));
        assert(act.setupInitial==UINT(tick>=6)&&act.setupRepeat==UINT(tick>=10));
        assert(act.musicCalls==UINT(tick>=3)&&act.cameras==UINT(tick>=6)+UINT(tick>=10));
        assert(act.title==UINT(!ending&&tick>=6)&&act.ending==UINT(ending&&tick>=6));
        assert(act.fade==UINT(!ending&&tick>=15));
        assert(act.missionDelete==UINT(tick>=9)+UINT(tick>=75)&&act.cameraDelete==act.missionDelete);
        assert(act.slotsDelete==UINT(tick==76)&&act.selfDelete==act.slotsDelete&&demo.deleted==(tick==76));
        assert(act.childDelete==2*UINT(tick>=9)+2*UINT(tick>=75)+2*UINT(tick>=76));
        assert(act.GetGlobal((eGLOBAL)1)==UINT(tick>=6));
        if(tick==6||tick==10){
            auto* camera=static_cast<CDemoCamera*>(act.GetAction(eACTID_DEMOCAMERA));
            assert(camera&&camera->entries==entries[demo.index-1].cameras&&camera->entryCount==1&&
                   camera->entry==0&&camera->entryFrame==0&&camera->keyTime==0.0f&&!camera->ready);
            for(unsigned i=0;i<4;++i)
                assert(act.GetGlobal(eGLOBAL(eGLOBAL_KEYRECORD_BASE+i))==
                    static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(entries[demo.index-1].players[i])));
        }
        trace.fields(tick,act.m_dwFrameCount,act.m_dwAnimFrame,demo.index,demo.timer,demo.first,demo.loading,
          demo.waiting,demo.faded,demo.deleted,act.missionCreate,act.setupInitial,act.setupRepeat,act.musicCalls,
          act.musicId,act.cameras,act.title,act.ending,act.fade,act.missionDelete,act.cameraDelete,act.slotsDelete,
          act.selfDelete,act.childDelete,act.reads,act.execs,act.diagnosticTicks,act.disarms,act.m_bCoveredPause,act.m_bEvent,
          act.m_bFreezeCam,act.m_bUncoveredPause,act.GetGlobal((eGLOBAL)1));
        for(unsigned i=0;i<4;++i)trace.word(act.GetGlobal(eGLOBAL(eGLOBAL_CHARID_P1+i)));
        trace.fields(act.GetGlobal(eGLOBAL_CHAPTER),act.GetGlobal(eGLOBAL_MISSIONDIGITS34));
    }
    // "Fine attesa" non è successo: il test richiede l'azione terminale.
    assert(demo.deleted&&act.slotsDelete==1&&act.selfDelete==1);
    return trace.hash;
}
static std::uint64_t runInput(unsigned sequence){
    FixtureActMan act;g_lpActMan=&act;
    act.SetGlobal((eGLOBAL)11,sequence);
    // Input sintetico raw LE: 2+1+2 tick, non 5 pressioni. Decoder reale.
    const std::uint8_t raw[]={2,0,255,255,9,0,0,0x10,
       1,0,0,0x80,0x12,0,0,0x20,2,0x80,0,0,0x21,0,0,0x30};
    InputRecord records[3]{};
    assert(jet2::xbox360::disc::demo_input_to_native(raw,sizeof raw,records));
    assert(records[0].frames==2&&records[0].stickMagnitude==0xffff&&records[2].frames==0x8002);
    CPlayerInput replay;replay.record=records;
    static constexpr UINT index[]={0,0,1,2,2,2},left[]={2,1,1,2,1,0};
    static constexpr UINT buttons[]={0x90009,9,0x120012,0x210021,0x21,0};
    static constexpr UINT angle[]={0x1000,0x1000,0x2000,0x3000,0x3000,0};
    static constexpr UINT magnitudeBits[]={0x3f800000,0x3f800000,0x3f000080,0,0,0};
    Trace trace;
    for(UINT t=0;t<6;++t){
        replay.ReplayTick();
        assert(!replay.atRecordStart&&replay.record==records+index[t]&&replay.recordFramesLeft==left[t]);
        assert(replay.buttonMask==buttons[t]&&replay.stickAngle==angle[t]&&floatBits(replay.stickMagnitude)==magnitudeBits[t]);
        const bool ended=t==5;
        assert(replay.deleted==(ended&&(sequence==2||sequence==3)));
        assert(replay.state==(ended&&sequence!=2&&sequence!=3?6u:1u));
        const auto expected=ended?InputRecord{}:records[index[t]];
        assert(std::memcmp(&replay.lastInput,&expected,sizeof expected)==0);
        trace.fields(t+1,replay.record-records,replay.recordFramesLeft,replay.atRecordStart,replay.state,
          replay.deleted,replay.stickAngle,floatBits(replay.stickMagnitude),replay.buttonMask,
          replay.lastInput.frames,replay.lastInput.stickMagnitude,replay.lastInput.buttons,replay.lastInput.stickAngle,
          act.replayDelete,act.childDelete);
    }
    assert(replay.deleted||(replay.state==6));
    return trace.hash;
}
int main(){
    const auto title=runDemo(false),ending=runDemo(true),deleted=runInput(2),idle=runInput(0);
    std::printf("JET2_NATIVE_STOCK_REPLAY trace title=%016llx ending=%016llx input-delete=%016llx input-idle=%016llx\n",
        (unsigned long long)title,(unsigned long long)ending,(unsigned long long)deleted,(unsigned long long)idle);
    // I digest fissi derivano dal riferimento indipendente a tick
    // espliciti, verificato dal report e dalla regressione host.
    assert(title==0x955190ea1e17f173ULL&&ending==0xaccb88f3be853413ULL&&
           deleted==0x4b39f9d39f2983f3ULL&&idle==0x33ad94bf4596ea75ULL);
    std::puts("JET2_NATIVE_STOCK_REPLAY PASS");
    return 0;
}
