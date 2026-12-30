#pragma once
#include "JSRF/Files/PlayerFileLoaders.hpp"
#include "JSRF/Files/CResourceManager.hpp"
#include "JSRF/Files/SaveData.hpp"
#include "JSRF/Player/Motion.hpp"
#include "JSRF/Sound/CTrtSoundXbox.hpp"

namespace jet2_character_fixture {
constexpr UINT charID=0, sharedID=1, flagLoad=0x1A5, flagWait=0x1A6, flagFree=0x1A7;
constexpr DWORD textureKey=0xD1000014;
inline bool flag(UINT id) {return g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_MISSION,id)!=0;}
inline unsigned registered(eFILETYPE type=eFILETYPE_PLAYER) {
    unsigned count=0;
    for(auto* r=g_ResourceManager.m_lpFront;r;r=r->lpNext)
        if(r->resType==type&&r->dwResId==charID) ++count;
    return count;
}
inline bool bank(CTrtSoundXbox* sound,UINT id,UINT count) {
    if(!sound)return false;
    int slot=sound->FindWavInfo(id);
    return slot>=0 && sound->wavInfoArrs[slot] && sound->wavInfoArrs[slot]->count==count &&
           sound->managers[id];
}
inline bool loaded(FileManager* fm,CTrtSoundXbox* sound) {
    if(!fm||!FileCheck(eFILETYPE_PLAYER,charID)||registered()!=1||fm->commonSoundUsers!=1||
       fm->playerSoundUsers[charID]!=1||!bank(sound,10,36)||!bank(sound,11,26))return false;
    auto* ch=fm->characters;
    auto* shared=fm->sharedAnims;
    if(!ch||ch->next||ch->charId!=charID||ch->current||!ch->requested||!ch->hasAnims||
       ch->animsId!=sharedID||!ch->hasCommonSounds||!ch->hasPlayerSounds||ch->pvFileId!=11||
       ch->textureCount!=1||ch->textureKeys[0]!=textureKey||!shared||shared->next||
       shared->id!=sharedID||shared->refCount!=1||!shared->stats||!shared->tables||
       shared->stats->stats.maxStamina!=101)return false;
    auto* stats=static_cast<PlayerStatsBlock*>(FileGet(eFILETYPE_PLAYER,charID,6,0));
    auto* tables=static_cast<PlayerTables*>(FileGet(eFILETYPE_PLAYER,charID,7,0));
    auto* m0=static_cast<Motion*>(FileGet(eFILETYPE_PLAYER,charID,4,0));
    auto* m1=static_cast<Motion*>(FileGet(eFILETYPE_PLAYER,charID,4,1));
    auto* model=static_cast<CLayeredModel*>(FileGet(eFILETYPE_PLAYER,charID,0,0));
    if(!stats||stats!=ch->binStats||stats->stats.maxStamina!=137||stats->probePoints[0].y!=-2.5f||
       !tables||tables!=shared->tables||tables->comboStarts[0]!=7||!m0||m0!=shared->motions[0]||
       !m1||m1!=ch->binMotions[1]||m0->frames!=2||m1->frames!=2||!m0->keys||!m1->keys||
       !m0->keys[0].arrays.translation||!m1->keys[0].arrays.translation||
       m0->keys[0].arrays.translation[1].x!=0.125f||m1->keys[0].arrays.translation[1].x!=0.375f||
       !model||model!=ch->models[0]||!model->entryList||model->matrixCount!=1||
       !model->matrices||!model->meshes||!model->partTextures||model->partTextures[0]!=1||
       model->partTextures[1]!=textureKey)return false;
    int tex=g_textureSlots.getTexIndex(textureKey);
    return tex>=0&&tex<g_textureCount&&g_textures&&g_textures[tex];
}
inline bool freed(FileManager* fm,CTrtSoundXbox* sound) {
    return fm && sound && !FileCheck(eFILETYPE_PLAYER,charID) && !registered() &&
           !fm->characters && !fm->sharedAnims && fm->commonSoundUsers==0 &&
           fm->playerSoundUsers[charID]==0 && sound->FindWavInfo(10)<0 &&
           sound->FindWavInfo(11)<0 && g_textureSlots.getTexIndex(textureKey)<0;
}
inline const char* run(CMission* m,CMissionManager* mgr) {
    auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
    auto* sound=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
    if(!fm||!sound||!m||m->bin->nonblockingCmds.count!=3||
       flag(flagLoad)||flag(flagWait)||flag(flagFree)||!freed(fm,sound))
        return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: initial state";
    const auto* cmds=static_cast<Cmd*>(m->bin->nonblockingCmds.offset.p);
    if(!cmds||cmds[0].header.opcode!=CMD_LOADCHARACTER||cmds[1].header.opcode!=CMD_WAIT||
       cmds[2].header.opcode!=CMD_FREECHARACTER)
        return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: parsed script";
    bool seenPending=false,seenLoad=false;
    unsigned waitTicks=0;
    for(unsigned tick=0;tick<1200;++tick) {
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal||g_lpActMan->GetAction(eACTID_MISSION)!=m||
           g_lpActMan->GetAction(eACTID_MISSIONMANAGER)!=mgr||m->setupProgress!=3||
           m->nextSwitcherFunction!=0xF||mgr->execSwitchValue!=7)
            return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: original mission tick";
        if(m->hasPendingLoaderCmd)seenPending=true;
        if(!seenLoad&&flag(flagLoad)) {
            if(!seenPending||flag(flagWait)||flag(flagFree)||m->hasPendingLoaderCmd||
               m->pendingWaitCmd!=&cmds[1]||m->pendingWaitFrames!=60||!loaded(fm,sound))
                return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: load/register";
            seenLoad=true;
            jet2_core_log("JET2_SYNTHETIC_CHARACTER_SCRIPT LOAD: original CMD45, native shared/character resources and live banks");
        } else if(seenLoad) {
            ++waitTicks;
            if(!flag(flagWait)) {
                if(waitTicks>=60||flag(flagFree)||m->pendingWaitCmd!=&cmds[1]||
                   m->pendingWaitFrames!=60-static_cast<int>(waitTicks)||registered()!=1)
                    return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: wait countdown";
            } else {
                if(waitTicks!=60||!flag(flagFree)||m->pendingWaitCmd||m->hasPendingLoaderCmd||
                   IsReadPending()||!freed(fm,sound))
                    return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: free/resource cleanup";
                for(unsigned id=eACTID_PLAYER_MIN;id<=eACTID_PLAYER_MAX;++id)
                    if(g_lpActMan->GetAction(static_cast<eACTID>(id)))
                        return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: unexpected player";
                jet2_core_log("JET2_SYNTHETIC_CHARACTER_SCRIPT WAIT_FREE: 60 actual ticks, original CMD59, resources and flags");
                return nullptr;
            }
        }
        Sleep(1);
    }
    return "JET2_SYNTHETIC_CHARACTER_SCRIPT FAIL: timeout";
}
}
