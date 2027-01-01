#pragma once
// Sola osservazione del vero CMD72 e della porta XAM 2; mai scrivere input di
// gioco, coordinate, velocità, visibilità, camera o flag missione.
#include "player_spawn_oracle.hpp"
#include "live_stage_visibility_oracle.hpp"
#include "native_pad_select.hpp"
#ifdef JET2_SYNTHETIC_TITLE_OBJECTIVE
#include "title_objective_oracle.hpp"
#endif
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
#include "live_player_visual_oracle.hpp"
#endif
extern UINT g_objectCount;
extern "C" int TitleLivePadStick(int);
extern "C" int TitleLivePadRawLY();
extern "C" void Jet2TitleVisualTrace(bool);
#ifdef JET2_SYNTHETIC_TITLE_GRIND
#include "title_grind_oracle.hpp"
#endif
namespace jet2_title_live {
constexpr unsigned firstFlag=0x1B0,bodyKey=0xD1000014,ribbonKey=0xD1000015,miscKey=0xD1000016;
constexpr unsigned physical=2,logical=4;
constexpr eACTID inputID=eACTID_PLAYERINPUT_MIN;
using jet2_spawn_fixture::finiteValue;
using jet2_spawn_fixture::finiteVector;
using jet2_spawn_fixture::emptyScene;
using jet2_spawn_fixture::texture;
using jet2_character_fixture::flag;
using jet2_character_fixture::bank;
inline bool fixture_ready(){
    const char expected[]="JET2_TITLE_LIVE_STORY_FIXTURE_V1\n";
    char actual[sizeof expected]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_live_story.id","rb");if(!f)return false;
    bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::memcmp(actual,expected,sizeof(expected)-1)&&!std::ferror(f);
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
    std::fclose(f);return ok&&jet2_live_visual::fixture_ready();
#elif defined(JET2_SYNTHETIC_TITLE_OBJECTIVE)
    std::fclose(f);return ok&&jet2_title_objective::fixture_ready();
#elif defined(JET2_SYNTHETIC_TITLE_GRIND)
    std::fclose(f);return ok&&jet2_title_grind::fixture_ready();
#else
    std::fclose(f);return ok;
#endif
}
inline unsigned registered(eFILETYPE type){unsigned n=0;for(auto* r=g_ResourceManager.m_lpFront;r;r=r->lpNext)if(r->resType==type&&r->dwResId==0)++n;return n;}
inline bool flags(unsigned completed){for(unsigned i=0;i<8;++i)if(flag(firstFlag+i)!=(i<completed))return false;return true;}
inline bool native_command(CMission* m){
#ifdef JET2_SYNTHETIC_TITLE_OBJECTIVE
    if(!m||!m->bin||m->bin->missionFlags[4]!=0x62A||m->bin->multipleControllers||m->bin->coordinates.count!=1||m->bin->nonblockingCmds.count!=10||m->bin->blockingCmds.count!=1||m->bin->missionExits.count!=1||m->bin->planeRegions.count!=1||m->bin->listenerCmds.count!=1)return false;
    auto* cmds=static_cast<const Cmd*>(m->bin->nonblockingCmds.offset.p);
    auto* block=static_cast<const Cmd*>(m->bin->blockingCmds.offset.p);
    auto* exit=static_cast<const MissionExit*>(m->bin->missionExits.offset.p);
    auto* listener=static_cast<const Cmd*>(m->bin->listenerCmds.offset.p);
    constexpr int codes[]={44,52,92,72,87,93,77,87,58,66};
    constexpr int args[]={0,0,0,0,1,0,0,1,0,0};
    if(!cmds||!block||!exit||!listener||block->header.opcode!=CMD_EXITMISSION||block->args[0].i||exit->opcode!=254||listener->header.opcode!=CMD_LISTENPLAYERPASSEDPLANE||listener->args[0].i||listener->args[2].i)return false;
    for(unsigned i=0;i<10;++i)if(cmds[i].header.opcode!=codes[i]||cmds[i].args[0].i!=args[i])return false;
    for(unsigned i=1;i<6;++i)if(cmds[3].args[i].i)return false;
#else
    if(!m||!m->bin||m->bin->missionFlags[4]!=0x62A||m->bin->multipleControllers||m->bin->coordinates.count!=1||m->bin->nonblockingCmds.count!=8||m->bin->blockingCmds.count!=1||m->bin->missionExits.count!=1)return false;
    auto* cmds=static_cast<const Cmd*>(m->bin->nonblockingCmds.offset.p);
    auto* block=static_cast<const Cmd*>(m->bin->blockingCmds.offset.p);
    auto* exit=static_cast<const MissionExit*>(m->bin->missionExits.offset.p);
    constexpr int codes[]={44,52,72,87,77,87,58,66};
    constexpr int args[]={0,0,0,1,0,1,0,0};
    if(!cmds||!block||!exit||block->header.opcode!=CMD_EXITMISSION||block->args[0].i||exit->opcode!=254)return false;
    for(unsigned i=0;i<8;++i)if(cmds[i].header.opcode!=codes[i]||cmds[i].args[0].i!=args[i])return false;
    for(unsigned i=1;i<6;++i)if(cmds[2].args[i].i)return false;
#endif
    return true;
}
inline bool loaded(FileManager* fm,CTrtSoundXbox* sound){
    auto* ch=fm->characters;auto* shared=fm->sharedAnims;
    if(!FileCheck(eFILETYPE_CURRENT_PLAYER,0)||registered(eFILETYPE_CURRENT_PLAYER)!=1||!FileCheck(eFILETYPE_MISC,0)||registered(eFILETYPE_MISC)!=1||
       !fm->miscFiles||fm->miscFiles->textureKeysFirst[2]!=miscKey||!ch||ch->next||ch->charId!=6||!ch->current||ch->requested||!ch->hasAnims||ch->animsId!=0||ch->pvFileId!=19||
       !ch->binStats||ch->binStats->stats.maxStamina!=137||!shared||shared->next||shared->id!=0||shared->refCount!=1||!shared->stats||shared->stats->stats.maxStamina!=101||
       ch->textureCount!=1||ch->textureKeys[0]!=bodyKey||ch->ribbonTextureKeys[0]!=ribbonKey||!texture(bodyKey)||!texture(ribbonKey)||!texture(miscKey)||
       fm->commonSoundUsers!=1||fm->playerSoundUsers[6]!=1||!bank(sound,10,36)||!bank(sound,19,26))return false;
    for(int id:{0,1,2,5,9}){
        auto* model=ch->models[id];
        if(!model||reinterpret_cast<uintptr_t>(model)==UINTPTR_MAX||model!=FileGet(eFILETYPE_CURRENT_PLAYER,6,0,id))return false;
    }
    for(int id:{0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x41,0x42,0x43,0x44,0x4C,0x4D,0x4E,0x4F,0x50,0x55,0x56,0x5D,0x5E,0x105}){
        auto* motion=shared->motions[id];if(!motion||motion!=FileGet(eFILETYPE_CURRENT_PLAYER,6,4,id)||motion->bones!=18||motion->frames!=2)return false;
    }
#ifdef JET2_SYNTHETIC_TITLE_GRIND
    for(int id:{0xD9,0xDA,0xDB,0xDC,0xE0,0xE1,0xE2,0xE3}){auto* motion=shared->motions[id];if(!motion||motion!=FileGet(eFILETYPE_CURRENT_PLAYER,6,4,id)||motion->bones!=18||motion->frames!=2)return false;}
#endif
    return true;
}
inline bool released(FileManager* fm,CTrtSoundXbox* sound){
    return fm&&sound&&!registered(eFILETYPE_CURRENT_PLAYER)&&!registered(eFILETYPE_MISC)&&!fm->characters&&!fm->sharedAnims&&fm->commonSoundUsers==0&&fm->playerSoundUsers[6]==0&&sound->FindWavInfo(10)<0&&sound->FindWavInfo(19)<0&&
        !fm->miscFiles&&!fm->miscFilesLoading&&!FileCheck(eFILETYPE_MISC,0)&&g_textureSlots.getTexIndex(bodyKey)<0&&g_textureSlots.getTexIndex(ribbonKey)<0&&g_textureSlots.getTexIndex(miscKey)<0;
}
struct Observation {
#ifdef JET2_SYNTHETIC_TITLE_GRIND
    jet2_title_grind::Observation grind;bool grindReported=false;
#endif
    unsigned initialCurves=g_cubicCurveCount;
    const float* initialWeights=g_cubicWeights;
    unsigned beforeObjects=0,beforeYaw=0,beforeKept=0;
    unsigned long beforeFrame=0;
    uint64_t beforeSerial=0;
    bool tracing=false;unsigned traceFrames=0;
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
    bool visualTracing=false,seenVisual=false;unsigned visualFrames=0;
#endif
    bool beforeCamera=false,seenDraw=false,seenLoad=false,seenRemove=false,seenFree=false,charPending=false,miscPending=false;
    bool primed=false,primeObserved=false;
    unsigned blinkMask=0;
    unsigned samples=0,neutralTicks=0,lastActorFrame=0,startTick=0,exitTick=0,exit100Tick=0,contacts=0;
    int lastPacket=10;
    float previousSpeed=0,previousX=1,previousZ=-1,pressEndSpeed=0,pressEndZ=-1;
    eACTID child=eACTID_NOTINDEXED,cameraID=eACTID_NOTINDEXED;
    void before(){
        beforeObjects=g_objectCount;beforeFrame=HostFrameNumber();beforeSerial=Jet2StageCaptureSerial();
        auto* c=cameraID==eACTID_NOTINDEXED?nullptr:static_cast<PlayerCamera*>(g_lpActMan->GetAction(cameraID));
        beforeCamera=c!=nullptr;if(c){beforeYaw=c->viewYaw;beforeKept=c->hasKeptYaw;}
        tracing=beforeCamera&&!seenDraw&&traceFrames<4;
        if(tracing){++traceFrames;char line[110];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE TRACE_BEGIN: original camera RunFrame frame=%lu",beforeFrame);jet2_core_log(line);Jet2TitleVisualTrace(true);}
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
        // Il primo draw B56 avviene durante la dissolvenza stock. Manteniamo
        // quel draw e l'input invariati; fotografiamo il primo frame successivo
        // già completamente libero da entrambe le dissolvenze.
        visualTracing=beforeCamera&&seenDraw&&!seenVisual&&!visualFrames&&jet2_live_visual::fade_clear(c);
        if(visualTracing){++visualFrames;char line[120];std::snprintf(line,sizeof line,"JET2_LIVE_VISUAL TRACE_BEGIN: original camera RunFrame frame=%lu",beforeFrame);jet2_core_log(line);Jet2TitleVisualTrace(true);}
#endif
    }
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
    void after(){
        if(tracing){Jet2TitleVisualTrace(false);char line[140];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE TRACE_END: original camera RunFrame frame=%lu after=%lu serial=%llu",beforeFrame,HostFrameNumber(),static_cast<unsigned long long>(Jet2StageCaptureSerial()));jet2_core_log(line);}
        if(visualTracing){Jet2TitleVisualTrace(false);char line[140];std::snprintf(line,sizeof line,"JET2_LIVE_VISUAL TRACE_END: original camera RunFrame frame=%lu after=%lu serial=%llu",beforeFrame,HostFrameNumber(),static_cast<unsigned long long>(Jet2StageCaptureSerial()));jet2_core_log(line);}
    }
#else
    void after(){if(tracing){Jet2TitleVisualTrace(false);char line[140];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE TRACE_END: original camera RunFrame frame=%lu after=%lu serial=%llu",beforeFrame,HostFrameNumber(),static_cast<unsigned long long>(Jet2StageCaptureSerial()));jet2_core_log(line);}}
#endif
    const char* actor(CMission* m,CPlayerSlots* slots,FileManager* fm){
        auto* in=static_cast<CPlayerInput*>(g_lpActMan->GetAction(inputID));
        if(!in)return child==eACTID_NOTINDEXED&&emptyScene()?nullptr:"missing live input";
        auto& setup=slots->arr[0];
        if(in->getParentAction()!=m||slots->stateIDs[0]!=inputID||in->playerMember!=&slots->perPlayer[0]||in->playerMember!=setup.member||
           setup.screenIndex!=0||setup.controller!=4||setup.charId!=6||in->controllerIndex||in->controller!=4||in->state!=0||
           in->childActID<eACTID_PLAYER_MIN||in->childActID>eACTID_PLAYER_MAX||in->cameraActID<eACTID_PLAYERCAMERA_MIN||in->cameraActID>eACTID_PLAYERCAMERA_MAX||
           g_activeController!=2||g_lpActMan->GetGlobal(eGLOBAL_KEYRECORD_BASE)!=0)return "live CMD72 ownership/logical pad";
        auto* p=static_cast<CPlayer*>(g_lpActMan->GetAction(in->childActID));
        auto* c=static_cast<PlayerCamera*>(g_lpActMan->GetAction(in->cameraActID));
        if(!p||!c||p->getParentAction()!=in||p->controllerIndex||p->charID!=6||p->cameraActID!=in->cameraActID||c->getParentAction()!=p||c->viewportIndex!=0||
           p->staminaMax!=137||p->stats!=&fm->characters->binStats->stats||p->models[0]!=fm->characters->models[0])return "player/camera/stats ownership";
        for(const auto& move:p->stats->move)if(move.flatSkateSpeed!=1.f||move.skateAccel!=.05f||move.maxSkateSpeed!=2.5f)return "original synthetic physical stats";
        for(unsigned id=eACTID_PLAYERINPUT_MIN;id<=eACTID_PLAYERCAMERA_MAX;++id)if(id!=inputID&&id!=in->childActID&&id!=in->cameraActID&&g_lpActMan->GetAction(static_cast<eACTID>(id)))return "unexpected extra actor";
        if(child==eACTID_NOTINDEXED){
            const auto& start=setup.member->startPosition;
            if(start.x!=1.f||start.y!=0.f||start.z!=-1.f||!p->jumpCurve||!p->blendCurve||!p->unusedBlendCurve||g_cubicCurveCount!=initialCurves+3||!g_cubicWeights)return "live spawn position/curves";
            child=in->childActID;cameraID=in->cameraActID;
            jet2_core_log("JET2_TITLE_LIVE ACTOR: original CMD72 slot0 char6 logical4 physical2, camera viewport0 and curves");
        }
        if(child!=in->childActID||cameraID!=in->cameraActID||p->frameCounter<lastActorFrame)return "live actor replaced";
        // Anche la palpebra naturale (slot2) deve appartenere al player, senza
        // modificare l'animazione o sostituire un modello non registrato.
        for(unsigned id:p->partModels){
            if(id>=13||!p->models[id]||reinterpret_cast<uintptr_t>(p->models[id])==UINTPTR_MAX||
               p->models[id]!=fm->characters->models[id])return "live original part model ownership";
        }
        if(p->frameCounter==lastActorFrame)return nullptr;
        lastActorFrame=p->frameCounter;
        const unsigned part=p->partModels[0];
        if(part!=1&&part!=2)return "unexpected synthetic live part0 animation";
        if(part==2&&!(blinkMask&2)){
            char line[120];
            std::snprintf(line,sizeof line,"JET2_TITLE_LIVE BLINK: original part0 slot2 registered frame=%u",unsigned(p->frameCounter));
            jet2_core_log(line);
        }
        blinkMask|=part==2?2:1;
        const auto pos=p->position;
        if(!finiteVector(pos)||!finiteValue(p->speedForwards)||!jet2_spawn_fixture::validPose(p->pose)||!p->colliderSphere1||p->colliderSphere1->partCnt!=1||!p->colliderSphere1->parts||!finiteValue(p->groundY)||!finiteValue(p->verticalSpeed)||p->dashTimer||p->boostTimer)return "live pose/physics";
#ifdef JET2_SYNTHETIC_TITLE_GRIND
        if(p->movementState!=MOVESTATE_GRIND)
#endif
        if(p->onGround){if(p->groundObjectId!=-1||p->surfaceFlags!=0x41||!finiteVector(p->groundPoint)||std::abs(p->groundPoint.y)>.001f||std::abs(p->groundPoint.x)>8.f||std::abs(p->groundPoint.z)>8.f)return "stock live ground";++contacts;}
        if(!seenDraw&&tracing&&beforeCamera&&!g_lpActMan->m_bDrawProfilingInfo&&HostFrameNumber()>beforeFrame&&Jet2StageCaptureSerial()>beforeSerial&&p->modelVisible&&g_objectCount>beforeObjects){
            auto* model=p->model(0);
            if(!model||p->modelIndex!=0||!model->matrices||model->matrixCount!=18||model->drawMode!=5||model->shaderIndex!=0||model->stage23Key!=0x102||!model->wholeMesh||model->wholeMesh->partCount!=1)
                return "original layered model draw state";
            if(!jet2_live_stage::visible_camera_and_player(c,p))return "camera/player region";
            seenDraw=true;char line[200];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE DRAW: camera viewport0 visible model=%d, stock object delta=%u frame=%lu after=%lu serial=%llu",p->modelIndex,g_objectCount-beforeObjects,beforeFrame,HostFrameNumber(),static_cast<unsigned long long>(Jet2StageCaptureSerial()));jet2_core_log(line);
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
            const auto* fade=jet2_live_visual::global_fade();
            if(!fade)return "missing stock fade manager";
            std::snprintf(line,sizeof line,"JET2_LIVE_VISUAL FIRST_FADE global=%08x over=%d camera=%08x frame=%lu",unsigned(fade->m_dwCurrentColour),int(fade->m_bFadeOver),unsigned(c->overlay),beforeFrame);jet2_core_log(line);
#endif
        }
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
        if(visualTracing&&!seenVisual){
            if(!beforeCamera||HostFrameNumber()!=beforeFrame+1||Jet2StageCaptureSerial()<=beforeSerial||!p->modelVisible||g_objectCount<=beforeObjects||!jet2_live_stage::visible_camera_and_player(c,p)||!jet2_live_visual::fade_clear(c))return "natural clear live player frame";
            char line[200];std::snprintf(line,sizeof line,"JET2_LIVE_VISUAL CLEAR_FADE global=00000000 over=1 camera=00000000 frame=%lu actor=%u",beforeFrame,unsigned(p->frameCounter));jet2_core_log(line);
            if(!jet2_live_visual::capture(c,p,Jet2StageCaptureSerial(),beforeFrame))return "original live player pixel oracle";
            seenVisual=true;std::snprintf(line,sizeof line,"JET2_LIVE_VISUAL DRAW: camera viewport0 visible model=%d, stock object delta=%u frame=%lu after=%lu serial=%llu",p->modelIndex,g_objectCount-beforeObjects,beforeFrame,HostFrameNumber(),static_cast<unsigned long long>(Jet2StageCaptureSerial()));jet2_core_log(line);
        }
#endif
        const auto& pad=g_inputs[physical];const auto* snapshot=jet2::xbox360::SelectLogicalPad(g_inputs,g_activeControllerInput,logical);
        if(!snapshot||snapshot!=&g_activeControllerInput||!pad.connected||std::memcmp(snapshot,&pad,sizeof pad)||g_inputs[0].connected||g_inputs[1].connected||g_inputs[3].connected||pad.heldButtonMask||pad.pressedButtonMask||pad.downButtonMask)return "live physical2 snapshot or neutral buttons";
        const int boundary=TitleLivePadRawLY(),tracker=g_lpMusashi->controllers[physical].lStickY;
        const unsigned packet=TitleMenuPadPacket();
        if(!primed){
            if(boundary||tracker||pad.lStickMagnitude||in->lastInput.stickMagnitude||std::abs(p->speedForwards)>.001f)return "live neutral warmup";
#ifdef JET2_SYNTHETIC_TITLE_GRIND
            if(p->movementState==MOVESTATE_GRIND||p->railOnStage||p->score||p->position.z>-.98f||p->position.z<-1.02f)return "grind neutral negative";
#endif
            if(p->onGround&&seenDraw&&beforeCamera&&++neutralTicks>=3){
                if(packet!=10||!TitleLivePadStick(24576))return "live XAM stick queue";
                primed=true;previousSpeed=p->speedForwards;previousX=pos.x;previousZ=pos.z;
                jet2_core_log("JET2_TITLE_LIVE PRIME: physical2 packet11 queued LY24576 after neutral actual player ticks");
            }
            return nullptr;
        }
        if(!primeObserved){
            if(packet!=11||boundary!=24576||tracker||pad.lStickMagnitude||in->lastInput.stickMagnitude)return "live original tracker latency";
            primeObserved=true;previousSpeed=p->speedForwards;previousX=pos.x;previousZ=pos.z;
            jet2_core_log("JET2_TITLE_LIVE LATENCY: actual XAM packet11, tracker and player still neutral");
            char line[150];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE BASE: frame=%u speed=%d x=%d z=%d",unsigned(p->frameCounter),int(previousSpeed*1000000.f),int(previousX*1000000.f),int(previousZ*1000000.f));jet2_core_log(line);
            return nullptr;
        }
#ifdef JET2_SYNTHETIC_TITLE_GRIND
        return grind.inspect(p,in,pad,packet,boundary,tracker,beforeYaw,beforeKept);
#else
        if(samples>=28)return (boundary||tracker||pad.lStickMagnitude||in->lastInput.stickMagnitude)?"live stick not released":nullptr;
        const bool active=samples<12;
        const int wantBoundary=samples<11?24576:0;
        const unsigned wantPacket=samples<11?11:12;
        const float want=active?(0.8f/std::sqrt(2.f)-0.25f)*2.2222223f:0.f;
        const unsigned quant=static_cast<unsigned>(pad.lStickMagnitude*65535.f);
        const unsigned yaw=active?beforeYaw&0xFFFF:0;
        if(!beforeCamera||beforeKept||packet!=wantPacket||boundary!=wantBoundary||tracker!=(active?-8000:0)||pad.lStickX||pad.lStickAngle||std::abs(pad.lStickMagnitude-want)>.00001f||
           in->lastInput.stickMagnitude!=quant||in->lastInput.stickAngle!=yaw||in->lastInput.buttons||!in->lastInput.frames||std::abs(p->stickMagnitudeHistory[0]-quant*1.52590219e-5f)>.00002f||p->stickAngleHistory[0]!=yaw)
            return "live XAM remap/quantization/camera yaw";
        float expected=previousSpeed+(float(quant)*1.52590219e-5f-previousSpeed)*.02f;
        if(!active&&std::abs(expected)<.05f)expected=0.f;
        if(!p->onGround||p->slopeAngle||std::abs(p->speedForwards-expected)>.003f||std::abs(pos.x-previousX)>.02f||pos.z<previousZ-.002f||pos.y<-.02f||pos.y>.02f||pos.z>7.5f)return "live physics acceleration/coast/ground";
        if(active&&(p->speedForwards<=previousSpeed+.001f||pos.z<=previousZ+.001f))return "live did not accelerate/move";
        if(!active&&p->speedForwards>previousSpeed+.001f)return "live did not decelerate";
        char line[270];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE SAMPLE tick=%u frame=%u packet=%u boundary=%d tracker=%d magnitude=%d quant=%u cameraYaw=%u inputYaw=%u speed=%d x=%d y=%d z=%d ground=%d",
           samples+1,unsigned(p->frameCounter),packet,boundary,tracker,int(pad.lStickMagnitude*1000000.f),quant,beforeYaw&0xFFFF,unsigned(in->lastInput.stickAngle),int(p->speedForwards*1000000.f),int(pos.x*1000000.f),int(pos.y*1000000.f),int(pos.z*1000000.f),int(!!p->onGround));jet2_core_log(line);
        ++samples;previousSpeed=p->speedForwards;previousX=pos.x;previousZ=pos.z;
        if(samples==11&&!TitleLivePadStick(0))return "live XAM stick release queue";
        if(samples==12){pressEndSpeed=p->speedForwards;pressEndZ=pos.z;}
        if(samples==28){if(pressEndSpeed<.1f||pressEndZ<-.5f||p->speedForwards>=pressEndSpeed-.01f||pos.z<=pressEndZ+.1f)return "live trajectory incomplete";jet2_core_log("JET2_TITLE_LIVE MOVEMENT: 12 physical axis ticks and 16 release ticks, original acceleration and coast");}
        return nullptr;
#endif
    }
#ifdef JET2_SYNTHETIC_TITLE_OBJECTIVE
    jet2_title_objective::Observation objective;
    const char* inspect_live(CMission* m,unsigned tick){
#else
    const char* inspect(CMission* m,unsigned tick){
#endif
        auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));auto* sound=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));auto* slots=static_cast<CPlayerSlots*>(g_lpActMan->GetAction(eACTID_PLAYERSLOTS));
        if(!fm||!sound||!slots||!m)return "live owner";
        const auto* cmds=static_cast<const Cmd*>(m->bin->nonblockingCmds.offset.p);
        if(!startTick){
            if(m->hasPendingLoaderCmd){if(m->pendingNonblockingCmdIndex==0)charPending=true;if(m->pendingNonblockingCmdIndex==1)miscPending=true;}
            if(!flag(firstFlag+2))return emptyScene()?nullptr:"premature live actor";
            if(!charPending||!miscPending||!loaded(fm,sound))return "live original resource registration";
            startTick=tick;seenLoad=true;char line[130];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE LOAD: CMD44 and CMD52, Yoyo current/shared, two banks and Misc registered tick=%u",tick);jet2_core_log(line);
        }
        unsigned elapsed=tick-startTick;
        if(elapsed<120){
            bool live=elapsed<60;
#ifdef JET2_SYNTHETIC_TITLE_OBJECTIVE
            if(!flags(live?3:5)||m->hasPendingLoaderCmd||m->pendingWaitCmd!=&cmds[live?4:7]||m->pendingWaitFrames!=(live?60:120)-int(elapsed)||!loaded(fm,sound))return "live objective script flags/countdown/resource";
#else
            if(!flags(live?3:5)||m->hasPendingLoaderCmd||m->pendingWaitCmd!=&cmds[live?3:5]||m->pendingWaitFrames!=(live?60:120)-int(elapsed)||!loaded(fm,sound))return "live script flags/countdown/resource";
#endif
            if(live)return actor(m,slots,fm);
#ifdef JET2_SYNTHETIC_TITLE_GRIND
            if(elapsed==60&&(!seenDraw||!grind.complete()||!contacts||blinkMask!=3))return "incomplete original grind before CMD77";
#else
            if(elapsed==60&&(!seenDraw||samples!=28||!contacts||blinkMask!=3))return "incomplete live render/input/physics";
#endif
#ifdef JET2_SYNTHETIC_TITLE_LIVE_VISUAL
            if(elapsed==60&&!seenVisual)return "no naturally clear visual frame before original actor removal";
#endif
            if(!seenRemove&&emptyScene()){
                if(g_cubicCurveCount!=initialCurves||g_cubicWeights!=initialWeights)return "live curve cleanup";
                seenRemove=true;char line[130];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE REMOVE: CMD77 after 60 ticks, original player/input/camera retired tick=%u",tick);jet2_core_log(line);
            }else if(seenRemove&&!emptyScene())return "live actor returned";
        }else if(!seenFree){
            if(elapsed!=120||!seenRemove||!emptyScene()||!flags(8)||m->pendingWaitCmd||m->hasPendingLoaderCmd||IsReadPending()||!released(fm,sound)||m->nextSwitcherFunction!=99||!m->currentBlockingCmd||m->currentBlockingCmd->header.opcode!=CMD_EXITMISSION)return "live CMD58/66 free/Exit254";
            seenFree=true;exitTick=tick;char line[130];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE FREE: second 60 ticks, CMD58/66, resources released and Exit254 dispatched tick=%u",tick);jet2_core_log(line);
#ifdef JET2_SYNTHETIC_TITLE_GRIND
        }else if(m->nextSwitcherFunction==100&&!exit100Tick){exit100Tick=tick;char line[100];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE EXIT100: original StartQuitExit tick=%u",tick);jet2_core_log(line);
            if(!grind.complete())return "grind incomplete at stock exit";grindReported=true;jet2_core_log("JET2_GRIND PASS: actual input, owned rail traversal, original CMD77 and resource retirement");
        }
#else
        }else if(m->nextSwitcherFunction==100&&!exit100Tick){exit100Tick=tick;char line[100];std::snprintf(line,sizeof line,"JET2_TITLE_LIVE EXIT100: original StartQuitExit tick=%u",tick);jet2_core_log(line);}
#endif
        return nullptr;
    }
#ifdef JET2_SYNTHETIC_TITLE_OBJECTIVE
    bool objectiveReported=false;
    const char* inspect(CMission* m,unsigned tick){
        if(const auto* issue=inspect_live(m,tick))return issue;
        auto* player=child==eACTID_NOTINDEXED?nullptr:static_cast<CPlayer*>(g_lpActMan->GetAction(child));
        if(const auto* issue=objective.inspect(m,player,samples,tick))return issue;
        if(exit100Tick&&!objectiveReported){
            if(!objective.complete())return "objective incomplete before original exit";
            objectiveReported=true;jet2_core_log("JET2_OBJECTIVE PASS: original CMD92, listener1, CMD93, live motion and quit");
        }
        return nullptr;
    }
    bool complete()const{return seenLoad&&seenDraw&&seenRemove&&seenFree&&samples==28&&contacts&&blinkMask==3&&exitTick==startTick+120&&exit100Tick==exitTick+1&&objective.complete()&&objectiveReported;}
#elif defined(JET2_SYNTHETIC_TITLE_GRIND)
    bool complete()const{return seenLoad&&seenDraw&&seenRemove&&seenFree&&contacts&&blinkMask==3&&exitTick==startTick+120&&exit100Tick==exitTick+1&&grind.complete()&&grindReported&&grind.retired();}
#elif defined(JET2_SYNTHETIC_TITLE_LIVE_VISUAL)
    bool complete()const{return seenVisual&&seenLoad&&seenDraw&&seenRemove&&seenFree&&samples==28&&contacts&&blinkMask==3&&exitTick==startTick+120&&exit100Tick==exitTick+1;}
#else
    bool complete()const{return seenLoad&&seenDraw&&seenRemove&&seenFree&&samples==28&&contacts&&blinkMask==3&&exitTick==startTick+120&&exit100Tick==exitTick+1;}
#endif
};
}
