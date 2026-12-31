#pragma once
// Sola osservazione dopo RunFrame: non invoca UpdateVisibleRegions,
// non cambia camera, regione, missione, buffer o draw list.
#include "JSRF/Event/Action.hpp"
#include "MUSASHI/MeshDescription.hpp"
#include "MUSASHI/CBufferEntryList.hpp"
#include "JSRF/Event/PlayerCamera.hpp"
#include "JSRF/Player/CPlayer.hpp"
#include "JSRF/Stage/CStageRegions.hpp"
#include <cmath>
#include <cstdio>
extern "C" void jet2_core_log(const char*);
namespace jet2_live_stage {
inline bool visible_camera_and_player(PlayerCamera* camera,CPlayer* player){
    if(!camera||!player||camera->getParentAction()!=player||
       player->cameraActID!=camera->m_ActID||g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED)!=1)return false;
    D3DVECTOR eye{camera->cameraPosition[0],camera->cameraPosition[1],camera->cameraPosition[2]};
    if(!std::isfinite(eye.x)||!std::isfinite(eye.y)||!std::isfinite(eye.z)||
       !std::isfinite(player->position.x)||!std::isfinite(player->position.y)||!std::isfinite(player->position.z))return false;
    const int cameraRegion=g_stageRegions.FindRegion(&eye,-1);
    const int playerRegion=g_stageRegions.FindRegion(&player->position,-1);
    const int visible=g_stageRegions.IsVisible(0);
    char line[180];std::snprintf(line,sizeof line,
        "JET2_LIVE_STAGE REGION camera=%d player=%d visible0=%d eye=%.3f,%.3f,%.3f",
        cameraRegion,playerRegion,visible,eye.x,eye.y,eye.z);jet2_core_log(line);
    return cameraRegion==0&&playerRegion==0&&visible!=0;
}
}
