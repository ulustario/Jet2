// Solo osservazione del replay originale del titolo. Non istanzia attori,
// non cambia input o stato; il caller mantiene il gate ADX/title e teardown.
#pragma once
#include "player_spawn_oracle.hpp"
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
#include "title_movement_oracle.hpp"
#endif
namespace jet2_title_replay {
constexpr eACTID inputID=eACTID_PLAYERINPUT_MIN;
constexpr unsigned firstFrames=8,secondFrames=12;
inline bool fixture_ready(){
    const char expected[]="JET2_TITLE_REPLAY_FIXTURE_V1\n";
    char actual[sizeof expected]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_replay.id","rb");
    if(!f)return false;
    bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::ferror(f)&&!std::memcmp(actual,expected,sizeof(expected)-1);
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
    std::fclose(f);return ok&&jet2_title_movement::fixture_ready();
#else
    std::fclose(f);return ok;
#endif
}
inline bool empty_scene(){return jet2_spawn_fixture::emptyScene();}
inline bool valid_preset(const PlayerStart* preset){
    if(!preset||preset->state!=1||preset->startFlags||preset->startSpeed||preset->recordOffset||preset->path||!preset->inputRecord||
       preset->startPosition.x!=1.f||preset->startPosition.y!=0.f||preset->startPosition.z!=-1.f)return false;
    const auto* stream=reinterpret_cast<const InputRecord*>(preset->inputRecord);
    return stream[0].frames==firstFrames&&stream[1].frames==(0x8000|secondFrames)&&
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
        stream[0].stickMagnitude==jet2_title_movement::magnitude&&!stream[0].buttons&&!stream[0].stickAngle&&
#else
        !stream[0].stickMagnitude&&!stream[0].buttons&&!stream[0].stickAngle&&
#endif
        !stream[1].stickMagnitude&&!stream[1].buttons&&!stream[1].stickAngle;
}
inline bool native_command(const MissionBin* bin){
    if(!bin||bin->resources.count!=1||!bin->resources.offset.p||bin->immediateCmds.count!=1||!bin->immediateCmds.offset.p)return false;
    const auto* r=static_cast<const Resource*>(bin->resources.offset.p);
    const auto* c=static_cast<const Cmd*>(bin->immediateCmds.offset.p);
    return r->resType==eFILETYPE_PLAYER&&r->dwResId==0&&!r->conditions.count&&!r->writes.count&&
        c->header.opcode==CMD_SPAWNPLAYER&&!c->header.conditions.count&&!c->header.writes.count&&
        c->args[0].i==0&&c->args[1].i==-1&&!c->args[2].i&&!c->args[3].i&&!c->args[4].i&&!c->args[5].i;
}
inline bool loaded(){
    auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
    auto* snd=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
    if(!fm||!snd||!FileCheck(eFILETYPE_PLAYER,0)||jet2_character_fixture::registered()!=1||
       fm->commonSoundUsers!=1||fm->playerSoundUsers[0]!=1||
       !jet2_character_fixture::bank(snd,10,36)||!jet2_character_fixture::bank(snd,11,26))return false;
    auto* ch=fm->characters;auto* shared=fm->sharedAnims;
    if(!ch||ch->next||ch->charId!=0||!ch->requested||!ch->hasAnims||ch->animsId!=1||
       !ch->hasCommonSounds||!ch->hasPlayerSounds||ch->pvFileId!=11||
       !ch->binStats||ch->binStats->stats.maxStamina!=137||!shared||shared->next||shared->id!=1||
       shared->refCount!=1||!shared->stats||shared->stats->stats.maxStamina!=101||!shared->tables||
       ch->textureCount!=1||ch->textureKeys[0]!=jet2_spawn_fixture::bodyKey||ch->ribbonTextureKeys[0]!=jet2_spawn_fixture::ribbonKey||
       !jet2_spawn_fixture::texture(jet2_spawn_fixture::bodyKey)||!jet2_spawn_fixture::texture(jet2_spawn_fixture::ribbonKey)||
       FileGet(eFILETYPE_CURRENT_PLAYER,0,6,0)!=ch->binStats||FileGet(eFILETYPE_CURRENT_PLAYER,0,7,0)!=shared->tables)return false;
    for(int id:{0,1,5,9})if(!ch->models[id]||ch->models[id]!=FileGet(eFILETYPE_CURRENT_PLAYER,0,0,id))return false;
    for(int id:{0x4C,0x55,0x56,0x105})if(!shared->motions[id]||shared->motions[id]!=FileGet(eFILETYPE_CURRENT_PLAYER,0,4,id)||shared->motions[id]->bones!=18||shared->motions[id]->frames!=2)return false;
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
    for(int id:jet2_title_movement::motions)if(!shared->motions[id]||
        shared->motions[id]!=FileGet(eFILETYPE_CURRENT_PLAYER,0,4,id)||
        shared->motions[id]->bones!=18||shared->motions[id]->frames!=2)return false;
#endif
    return true;
}
struct Observer{
    CPlayerInput* observedInput=nullptr; CPlayer* observedPlayer=nullptr;
    unsigned frames=0,lastRemaining=0,firstTicks=0,secondTicks=0;
    bool resource=false,first=false,second=false,terminal=false,defaultStats=false,retired=false;
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
    jet2_title_movement::Observation movement;
#endif
    const int initialCurves=g_cubicCurveCount;
    const float* initialWeights=g_cubicWeights;
    bool setup2(const MissionBin* bin){
        if(resource||!native_command(bin)||!loaded()||!empty_scene())return false;
        resource=true;jet2_core_log("JET2_TITLE_REPLAY RESOURCES: native PLAYER resource, 18-bone models and active silent banks");return true;
    }
    const char* inspect(CMission* mission,const PlayerStart* preset){
        auto* input=static_cast<CPlayerInput*>(g_lpActMan->GetAction(inputID));
        if(!input){
            if(!empty_scene())return "orphan input/player/camera";
            if(observedInput&&!retired){
                if(mission||!terminal||g_cubicCurveCount!=initialCurves||g_cubicWeights!=initialWeights)return "premature player retirement";
                retired=true;jet2_core_log("JET2_TITLE_REPLAY ACTOR_RETIRED: original input/player removed, curves released");
            }
            return nullptr;
        }
        if(!resource||!mission||mission->setupProgress!=3||mission->nextImmediateCmdIndex!=1||!valid_preset(preset)||retired)return "spawn without actual CMD72/preset";
        auto* slots=static_cast<CPlayerSlots*>(g_lpActMan->GetAction(eACTID_PLAYERSLOTS));
        if(!slots||slots->stateIDs[0]!=inputID||input->getParentAction()!=mission||input->controllerIndex!=0||input->controller!=-1||
           input->playerMember!=&slots->perPlayer[0]||input->playerMember!=slots->arr[0].member||slots->arr[0].controller!=-1||
           slots->arr[0].screenIndex!=4||slots->arr[0].charId!=0||input->cameraActID!=eACTID_NOTINDEXED||
           input->childActID<eACTID_PLAYER_MIN||input->childActID>eACTID_PLAYER_MAX)return "slot ownership";
        auto* p=static_cast<CPlayer*>(g_lpActMan->GetAction(input->childActID));
        auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
        if(!p||!fm||!fm->characters||p->getParentAction()!=input||p->controllerIndex!=0||p->charID!=0||p->cameraActID!=eACTID_NOTINDEXED||
           p->characterStats!=&fm->characters->binStats->stats||p->models[0]!=fm->characters->models[0]||p->staminaMax!=137)return "real player data/owner";
        for(unsigned id=eACTID_PLAYERINPUT_MIN;id<=eACTID_PLAYERCAMERA_MAX;++id)if(id!=inputID&&id!=static_cast<unsigned>(input->childActID)&&g_lpActMan->GetAction(static_cast<eACTID>(id)))return "unexpected camera/player";
        if(!observedInput){
            if(!loaded()||input->state!=1||!p->jumpCurve||!p->blendCurve||!p->unusedBlendCurve||g_cubicCurveCount!=initialCurves+3)return "real replay constructor";
            observedInput=input;observedPlayer=p;
            jet2_core_log("JET2_TITLE_REPLAY ACTOR: original CMD72 slot0 controller=-1 screen4, real CPlayerInput/CPlayer");
        }
        if(input!=observedInput||p!=observedPlayer||p->frameCounter<frames)return "actor replaced or frame reset";
        frames=p->frameCounter;
        if(!jet2_spawn_fixture::finiteVector(p->position)||!jet2_spawn_fixture::finiteValue(p->verticalSpeed)||
           (frames&&!jet2_spawn_fixture::validPose(p->pose)))return "nonfinite actual replay physics/pose";
        const auto* stream=reinterpret_cast<const InputRecord*>(preset->inputRecord);
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
        if(input->lastInput.buttons||input->lastInput.stickAngle||input->buttonMask||input->stickAngle)
            return "movement unexpected button/angle";
        if(input->state==6&&(input->lastInput.stickMagnitude||input->stickMagnitude))
            return "movement terminal input not neutral";
#else
        if(input->lastInput.buttons||input->lastInput.stickMagnitude||input->lastInput.stickAngle||input->buttonMask||input->stickMagnitude||input->stickAngle)return "replay not neutral";
#endif
        if(input->state==1){
            if(terminal||!(input->record==stream||input->record==stream+1))return "record outside native preset";
            if(input->atRecordStart){if(first||input->record!=stream)return "record restart";return nullptr;}
            if(p->stats!=&g_defaultStats)return "stock default stats not active";
            defaultStats=true;
            const unsigned left=input->recordFramesLeft;
            if(input->record==stream){
                if(second||!left||left>firstFrames||(!first&&left!=firstFrames)||(first&&left+1!=lastRemaining))return "first run count";
                if(!first){first=true;jet2_core_log("JET2_TITLE_REPLAY RUN0: native preset record[0], frames=8, default stats");}
                ++firstTicks;
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
                if(const auto* error=movement.inspect(input,p,0,firstTicks))return error;
#endif
            }else{
                if(!first||!left||left>secondFrames||(!second&&(lastRemaining!=1||firstTicks!=firstFrames||left!=secondFrames))||(second&&left+1!=lastRemaining))return "second run count";
                if(!second){second=true;jet2_core_log("JET2_TITLE_REPLAY RUN1: native record pointer +1, frames=12");}
                ++secondTicks;
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
                if(const auto* error=movement.inspect(input,p,1,secondTicks))return error;
#endif
            }
            lastRemaining=left;
        }else if(input->state==6){
            if(!second||secondTicks!=secondFrames||input->record!=stream+1||input->recordFramesLeft)return "terminal replay count";
            if(!terminal){
                if(lastRemaining!=1||!defaultStats||p->stats!=&g_defaultStats)return "terminal transition";
#ifdef JET2_SYNTHETIC_TITLE_MOVEMENT
                if(!movement.complete())return "movement incomplete trajectory";
                jet2_core_log("JET2_TITLE_MOVEMENT TRAJECTORY: original acceleration, ground contact and release deceleration");
#endif
                terminal=true;jet2_core_log("JET2_TITLE_REPLAY TERMINAL: state1->6 after exact 8+12 native input ticks");
            }else if(p->stats!=p->characterStats)return "stock stats restore after replay";
        }else return "unexpected replay state";
        return nullptr;
    }
    bool complete(){
        // If manager and mission retire together, inspect the empty scene here too.
        if(const auto* error=inspect(nullptr,nullptr)){jet2_core_log(error);return false;}
        return resource&&first&&second&&terminal&&defaultStats&&retired&&frames>=20&&!g_lpActMan->GetAction(eACTID_PLAYERSLOTS);
    }
    bool freed(){
        auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
        auto* snd=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
        if(!jet2_character_fixture::freed(fm,snd)||g_textureSlots.getTexIndex(jet2_spawn_fixture::ribbonKey)>=0)return false;
        jet2_core_log("JET2_TITLE_REPLAY RELEASE: original player resources, banks and texture keys released");return true;
    }
};
}
