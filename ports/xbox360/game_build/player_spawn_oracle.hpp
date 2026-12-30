#pragma once
#include <initializer_list>
#include "character_script_oracle.hpp"
#include "JSRF/Player/CPlayer.hpp"
#include "MUSASHI/Curves.hpp"

namespace jet2_spawn_fixture {
using jet2_character_fixture::flag;
using jet2_character_fixture::registered;
constexpr UINT slot=4, firstFlag=0x1B0;
constexpr eACTID inputID=static_cast<eACTID>(eACTID_PLAYERINPUT_MIN+slot);
constexpr DWORD bodyKey=jet2_character_fixture::textureKey, ribbonKey=0xD1000015, miscKey=0xD1000016;

inline bool flags(unsigned completed) {
    for(unsigned i=0;i<8;++i)
        if(flag(firstFlag+i)!=(i<completed))return false;
    return true;
}
inline bool texture(DWORD key) {
    const int index=g_textureSlots.getTexIndex(key);
    return index>=0 && index<g_textureCount && g_textures && g_textures[index];
}
inline bool released(FileManager* fm,CTrtSoundXbox* sound) {
    return jet2_character_fixture::freed(fm,sound) && !registered(eFILETYPE_MISC) &&
           !FileCheck(eFILETYPE_MISC,0) && !fm->miscFiles && !fm->miscFilesLoading &&
           g_textureSlots.getTexIndex(ribbonKey)<0 && g_textureSlots.getTexIndex(miscKey)<0;
}
inline bool loaded(FileManager* fm,CTrtSoundXbox* sound) {
    auto* ch=fm->characters;
    auto* shared=fm->sharedAnims;
    if(!FileCheck(eFILETYPE_PLAYER,0)||registered()!=1||!FileCheck(eFILETYPE_MISC,0)||
       registered(eFILETYPE_MISC)!=1||!fm->miscFiles||fm->miscFiles->textureKeysFirst[2]!=miscKey||
       !ch||ch->next||ch->charId!=0||!ch->requested||!ch->hasAnims||ch->animsId!=1||
       !ch->binStats||ch->binStats->stats.maxStamina!=137||!shared||shared->next||shared->id!=1||
       shared->refCount!=1||!shared->stats||shared->stats->stats.maxStamina!=101||
       ch->textureCount!=1||ch->textureKeys[0]!=bodyKey||ch->ribbonTextureKeys[0]!=ribbonKey||
       !texture(bodyKey)||!texture(ribbonKey)||!texture(miscKey)||
       fm->commonSoundUsers!=1||fm->playerSoundUsers[0]!=1||
       !jet2_character_fixture::bank(sound,10,36)||!jet2_character_fixture::bank(sound,11,26))return false;
    // Un offset rimasto relativo era sufficiente a superare il parser,
    // ma provocava una lettura a 0x2D68 nel costruttore del collider.
    for(const auto* stats : {ch->binStats,shared->stats}) {
        const auto* expected=reinterpret_cast<const BYTE*>(stats)+sizeof(PlayerStatsBlock);
        if(stats->collider.partCnt!=1||reinterpret_cast<const BYTE*>(stats->collider.parts)!=expected||
           stats->collider.parts[0].sphere.w!=0.4f)return false;
    }
    for(int id : {0,1,5,9})
        if(!ch->models[id]||ch->models[id]!=FileGet(eFILETYPE_CURRENT_PLAYER,0,0,id))return false;
    for(int id : {0x4C,0x55,0x56,0x105}) {
        auto* motion=shared->motions[id];
        if(!motion||motion!=FileGet(eFILETYPE_CURRENT_PLAYER,0,4,id)||
           motion->bones!=18||motion->frames!=2||!motion->keys)return false;
    }
    return true;
}
inline bool finiteValue(float value) {
    DWORD bits;
    static_assert(sizeof bits==sizeof value);
    std::memcpy(&bits,&value,sizeof bits);
    return (bits&0x7F800000)!=0x7F800000;
}
inline bool finiteVector(const D3DVECTOR& v) {
    return finiteValue(v.x)&&finiteValue(v.y)&&finiteValue(v.z);
}
inline bool validPose(const Motion* pose) {
    if(!pose||pose->frames!=1||pose->bones!=18||!pose->keys)return false;
    for(unsigned i=0;i<pose->bones;++i) {
        const auto& a=pose->keys[i].arrays;
        if(!a.translation||!a.rotation||!a.scale||!finiteVector(*a.translation)||!finiteVector(*a.scale))return false;
    }
    return true;
}
inline bool emptyScene() {
    for(unsigned id=eACTID_PLAYERINPUT_MIN;id<=eACTID_PLAYERCAMERA_MAX;++id)
        if(g_lpActMan->GetAction(static_cast<eACTID>(id)))return false;
    return true;
}
inline void sample(const CPlayer* p) {
    char msg[196];
    std::snprintf(msg,sizeof msg,"JET2_SYNTHETIC_PLAYER_SPAWN SAMPLE frame=%u state=%d anim=%d ground=%d flags=%x",
                  unsigned(p->frameCounter),int(p->movementState),int(p->poseAnimation),int(p->onGround),unsigned(p->surfaceFlags));
    jet2_core_log(msg);
}

// L'ID del figlio viene dal primo indice libero, non dal numero dello slot.
struct Observation {
    eACTID child=eACTID_NOTINDEXED;
    unsigned frames=0, contacts=0;
    const int initialCurves=g_cubicCurveCount;
    const float* initialWeights=g_cubicWeights;

    const char* inspect(CMission* m,CPlayerSlots* slots,FileManager* fm) {
        auto* input=static_cast<CPlayerInput*>(g_lpActMan->GetAction(inputID));
        if(!input)return child==eACTID_NOTINDEXED && emptyScene()?nullptr:
            "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: input lost or orphan actor";
        auto& setup=slots->arr[slot];
        if(input->getParentAction()!=m||slots->stateIDs[slot]!=inputID||
           input->playerMember!=&slots->perPlayer[slot]||input->playerMember!=setup.member||
           setup.screenIndex!=4||setup.controller!=-1||setup.charId!=0||
           input->controllerIndex!=slot||input->controller!=-1||input->cameraActID!=eACTID_NOTINDEXED||
           input->childActID<eACTID_PLAYER_MIN||input->childActID>eACTID_PLAYER_MAX)
            return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: slot or input";
        auto* p=static_cast<CPlayer*>(g_lpActMan->GetAction(input->childActID));
        if(!p||p->getParentAction()!=input||p->controllerIndex!=slot||p->charID!=0||
           p->cameraActID!=eACTID_NOTINDEXED||p->staminaMax!=137||
           p->stats!=&fm->characters->binStats->stats||p->models[0]!=fm->characters->models[0])
            return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: player ownership or stats";
        for(unsigned id=eACTID_PLAYERINPUT_MIN;id<=eACTID_PLAYERCAMERA_MAX;++id)
            if(id!=inputID&&id!=input->childActID&&g_lpActMan->GetAction(static_cast<eACTID>(id)))
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: extra input, player or camera";
        if(child==eACTID_NOTINDEXED) {
            const auto& start=setup.member->startPosition;
            if(start.x!=1.0f||start.y!=0.0f||start.z!=-1.0f)
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: start coordinate";
            if(!p->jumpCurve||!p->blendCurve||!p->unusedBlendCurve||
               p->jumpCurveCount!=13||p->blendCurveCount!=11||p->unusedBlendCurveCount!=11||
               !g_cubicWeights||g_cubicCurveCount!=initialCurves+3)
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: cubic curves";
            jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN CURVES: three cubic curves and shared weights");
            child=input->childActID;
            jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN ACTOR: CMD73, slot4, input and player without camera");
        }
        if(child!=input->childActID||p->frameCounter<frames)
            return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: player replaced or frame counter reset";
        if(p->frameCounter==frames)return nullptr;
        frames=p->frameCounter;
        if(frames==1||frames==30||frames==59)sample(p);
        if(!finiteVector(p->position)||!finiteValue(p->groundY)||!finiteValue(p->verticalSpeed)||
           !finiteValue(p->stageQueryRadius)||p->stageQueryRadius<=0||!p->colliderSphere1||
           p->colliderSphere1->partCnt!=1||!p->colliderSphere1->parts||
           !finiteValue(p->colliderSphere1->radius)||p->colliderSphere1->radius<=0)
            return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: physics or sphere";
        if(!validPose(p->pose))return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: pose";
        if(p->onGround) {
            if(p->groundObjectId!=-1||p->surfaceFlags!=0x41||p->groundAttribute!=0||
               !finiteVector(p->groundPoint)||p->groundPoint.y < -0.001f||p->groundPoint.y > 0.001f||
               p->groundPoint.x < -8||p->groundPoint.x > 8||p->groundPoint.z < -8||p->groundPoint.z > 8)
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: ground contact";
            if(++contacts==1)
                jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN GROUND: active player, stage contact and finite pose");
        }
        return nullptr;
    }
};

inline const char* run(CMission* m,CMissionManager* mgr) {
    auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
    auto* sound=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
    auto* slots=static_cast<CPlayerSlots*>(g_lpActMan->GetAction(eACTID_PLAYERSLOTS));
    if(!fm||!sound||!slots||!m||!m->bin||!emptyScene()||!flags(0)||!released(fm,sound))
        return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: initial state";
    const auto* cmds=static_cast<Cmd*>(m->bin->nonblockingCmds.offset.p);
    constexpr int opcodes[]={CMD_LOADCHARACTER,CMD_LOADMISC,CMD_SPAWNCHARACTER,CMD_WAIT,77,
                             CMD_WAIT,CMD_FREECHARACTER,CMD_FREEMISC};
    if(!cmds||m->bin->nonblockingCmds.count!=8||cmds[2].args[0].i!=slot||cmds[4].args[0].i!=slot)
        return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: script or slot";
    for(unsigned i=0;i<8;++i)
        if(cmds[i].header.opcode!=opcodes[i])return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: opcode";

    Observation actor;
    bool charPending=false, miscPending=false, removed=false;
    int start=-1;
    jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN ENTRY: RunCmds");
    for(int tick=0;tick<1200;++tick) {
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal||g_lpActMan->GetAction(eACTID_MISSION)!=m||
           g_lpActMan->GetAction(eACTID_MISSIONMANAGER)!=mgr||g_lpActMan->GetAction(eACTID_PLAYERSLOTS)!=slots||
           m->setupProgress!=3||m->nextSwitcherFunction!=0xF||mgr->execSwitchValue!=7)
            return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: scheduler";
        if(start<0) {
            if(m->hasPendingLoaderCmd) {
                if(m->pendingNonblockingCmdIndex==0)charPending=true;
                if(m->pendingNonblockingCmdIndex==1&&!miscPending) {
                    miscPending=true;
                    jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN MISC: CMD52 queued");
                }
            }
            if(!flag(firstFlag+2)) {
                if(!emptyScene())return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: premature actor";
                Sleep(1);
                continue;
            }
            if(!charPending||!miscPending||!loaded(fm,sound))
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: load/register";
            start=tick;
            jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN LOAD: CMD45 and CMD52, two registrations, motions, textures and banks");
        }
        // I tempi si misurano dall'esecuzione di CMD73, indipendentemente dal disco.
        const int elapsed=tick-start;
        if(elapsed<120) {
            const bool live=elapsed<60;
            if(!flags(live?3:5)||m->hasPendingLoaderCmd||m->pendingWaitCmd!=&cmds[live?3:5]||
               m->pendingWaitFrames!=(live?60:120)-elapsed)
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: flags or wait countdown";
            if(!loaded(fm,sound))return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: premature resource release";
            if(live) {
                if(const auto* failure=actor.inspect(m,slots,fm))return failure;
            } else {
                if(elapsed==60) {
                    char msg[128];
                    std::snprintf(msg,sizeof msg,"JET2_SYNTHETIC_PLAYER_SPAWN TICKS frames=%u contacts=%u",
                                  actor.frames,actor.contacts);
                    jet2_core_log(msg);
                    if(actor.frames<2||!actor.contacts)return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: missing physics or floor";
                }
                if(!removed&&emptyScene()) {
                    if(g_cubicCurveCount!=actor.initialCurves||g_cubicWeights!=actor.initialWeights)
                        return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: curve cleanup";
                    removed=true;
                    jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN REMOVE: CMD77 after 60 ticks, both actions gone before free");
                } else if(removed&&!emptyScene())return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: actor returned";
            }
        } else {
            if(!removed||!emptyScene()||!flags(8)||m->pendingWaitCmd||m->hasPendingLoaderCmd||
               IsReadPending()||!released(fm,sound))
                return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: deletion or resource cleanup";
            jet2_core_log("JET2_SYNTHETIC_PLAYER_SPAWN FREE: second 60 ticks, CMD59 and CMD66, resources released");
            return nullptr;
        }
        Sleep(1);
    }
    return "JET2_SYNTHETIC_PLAYER_SPAWN FAIL: timeout";
}
}
