#pragma once
#include "JSRF/Mission/CMission.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Mission/CModel.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "MUSASHI/MMath.hpp"
#include "live_floor_mask.hpp"
#include <cstdio>
#include <cstring>
extern "C" void jet2_core_log(const char*);
namespace jet2_live_floor {
inline bool fixture_ready(){
    constexpr char marker[]="JET2_TITLE_LIVE_FLOOR_FIXTURE_V1\n";char got[sizeof marker]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_live_floor.id","rb");if(!f)return false;
    const bool ok=std::fread(got,1,sizeof got,f)==sizeof(marker)-1&&!std::memcmp(got,marker,sizeof(marker)-1)&&!std::ferror(f);
    std::fclose(f);return ok;
}
inline bool loaded(){
    auto* mission=static_cast<CMission*>(g_lpActMan->GetAction(eACTID_MISSION));
    auto* stage=mission?static_cast<StageBin*>(mission->stageFile):nullptr;
#ifdef JET2_SYNTHETIC_TITLE_LIVE_SORTED
    if(!stage||!stage->models||stage->modelCnt!=4)return false;
#else
    if(!stage||!stage->models||stage->modelCnt!=2)return false;
#endif
    int slots[2]{};
    for(unsigned i=0;i<2;++i){
        const unsigned key=0xD2000001+i;auto& m=stage->models[i];
        if(m.kind!=1||m.lighting||m.refs<1||!m.model||!m.partTextures||m.partTextures[0]!=1||m.partTextures[1]!=key||
           m.model->drawMode!=6||m.model->stage1Key!=0xffffffff||m.model->partTextures!=m.partTextures||!m.model->meshes||
           m.model->meshes->partCount!=1||!m.model->meshes->parts||!m.model->meshes->entry||m.model->meshes->parts->triangles!=2||
           m.model->meshes->parts->firstIndex!=0||m.model->meshes->parts->partTextureIndex!=0)return false;
        slots[i]=g_textureSlots.getTexIndex(key);
        if(slots[i]<0||unsigned(slots[i])>=g_textureCount||!g_textures||!g_textures[slots[i]]||
           m.model->GetPartTexture(0)!=slots[i])return false;
        D3DSURFACE_DESC d{};D3DTexture_GetLevelDesc(g_textures[slots[i]],0,&d);
        if(d.Width!=4||d.Height!=4)return false;
    }
    if(slots[0]==slots[1]||stage->models[0].model==stage->models[1].model)return false;
    char line[160];std::snprintf(line,sizeof line,"JET2_LIVE_FLOOR LOADED: actual stage two distinct keys d2000001/d2000002 slots=%d,%d, two triangles each",slots[0],slots[1]);jet2_core_log(line);return true;
}
inline bool observe(PlayerCamera* c,CPlayer* player,const uint8_t* pixels,std::uint64_t serial,unsigned long frame){
    if(!c||!player||!pixels||!g_pMGameGLInterface||!loaded())return false;
    const auto& viewport=c->m_Viewport;auto* model=player->model(0);
    if(viewport.x1||viewport.y1||viewport.x2!=640||viewport.y2!=480||!model||!model->matrices||model->matrixCount!=18||c->cameraRoll)return false;
    const double tangent=Tan(c->cameraFov>>1),aspect=g_pMGameGLInterface->pixelAspect;
    P floor[2][4],actor[3];
    if(!project_floor(c->cameraPosition,c->cameraTarget,c->cameraRoll,tangent,aspect,floor)||
       !project_body(model->matrices[0].m,model->matrices[1].m,tangent,aspect,actor))return false;
    char line[360];
    std::snprintf(line,sizeof line,"JET2_LIVE_FLOOR CAMERA: frame=%lu serial=%llu eye=(%.9f,%.9f,%.9f) target=(%.9f,%.9f,%.9f) roll=%u tangent=%.9f aspect=%.9f",
        frame,static_cast<unsigned long long>(serial),c->cameraPosition[0],c->cameraPosition[1],c->cameraPosition[2],
        c->cameraTarget[0],c->cameraTarget[1],c->cameraTarget[2],c->cameraRoll,tangent,aspect);jet2_core_log(line);
    std::snprintf(line,sizeof line,"JET2_LIVE_FLOOR BODY: (%.9f,%.9f,%.9f)(%.9f,%.9f,%.9f)(%.9f,%.9f,%.9f)",
        actor[0].x,actor[0].y,actor[0].z,actor[1].x,actor[1].y,actor[1].z,actor[2].x,actor[2].y,actor[2].z);jet2_core_log(line);
    Result r{};const bool ok=mask(pixels,floor,actor,r);
    std::snprintf(line,sizeof line,"JET2_LIVE_FLOOR PIXELS: floor=%u,%u body=%u covered=%u errors=%u outside=%u minDepthGap=%.6f",
        r.floor[0],r.floor[1],r.body,r.covered,r.errors,r.outside,r.minSeparation);jet2_core_log(line);
    if(ok)jet2_core_log("JET2_LIVE_FLOOR PASS: actual original scene, two textures and foreground actor depth");
    return ok;
}
}
