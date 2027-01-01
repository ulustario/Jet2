#pragma once
#include "JSRF/Mission/CMission.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Mission/CModel.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "MUSASHI/MMath.hpp"
#include "live_sorted_mask.hpp"
#include <cstdio>
#include <cstring>
extern "C" void jet2_core_log(const char*);
namespace jet2_live_sorted {
inline bool fixture_ready(){
    constexpr char marker[]="JET2_TITLE_LIVE_SORTED_FIXTURE_V1\n";char got[sizeof marker]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_live_sorted.id","rb");if(!f)return false;
    const bool ok=std::fread(got,1,sizeof got,f)==sizeof(marker)-1&&!std::memcmp(got,marker,sizeof(marker)-1)&&!std::ferror(f);
    std::fclose(f);return ok;
}
inline bool observe(PlayerCamera* c,const uint8_t* pixels,std::uint64_t serial,unsigned long frame){
    auto* mission=static_cast<CMission*>(g_lpActMan->GetAction(eACTID_MISSION));
    auto* stage=mission?static_cast<StageBin*>(mission->stageFile):nullptr;
    if(!c||!pixels||!g_pMGameGLInterface||!stage||!stage->models||stage->modelCnt!=4||!stage->fileVisuals||stage->fileVisuals->count!=1||
       !stage->drawList||stage->drawCount!=2||!stage->drawList->next||stage->drawList->next->next)return false;
    auto* group=static_cast<StageObjectGroup*>(stage->fileVisuals->groups.p);
    if(!group||group->count!=4||!group->objects.p)return false;
    auto* objects=static_cast<StageObject*>(group->objects.p);
    P layers[2][4];float expectedDepth[2];
    const double tangent=Tan(c->cameraFov>>1),aspect=g_pMGameGLInterface->pixelAspect;
    if(!project(c->cameraPosition,c->cameraTarget,c->cameraRoll,tangent,aspect,layers,expectedDepth))return false;
    int slots[2]{};
    for(unsigned i=0;i<2;++i){
        const unsigned id=i+2,key=0xD2000003+i;
        const auto& object=objects[id];const auto& m=stage->models[id];
        if(object.model!=int(id)||object.type!=1||object.stage1VOffset!=(i?.375f:.125f))return false;
        for(unsigned j=0;j<12;++j)if(object.matrix[j]!=(j%5==0?1.f:0.f))return false;
        if(object.matrix[12]!=6.f||object.matrix[13]!=12.f||object.matrix[14]!=(i?4.f:-2.f)||object.matrix[15]!=1.f)return false;
        if(m.kind!=1||m.lighting||m.refs<1||!m.model||!m.partTextures||m.partTextures[0]!=1||m.partTextures[1]!=key||
           m.model->drawMode!=6||m.model->stage1Key!=0xffffffff||m.model->stage1VOffset!=object.stage1VOffset||m.model->partTextures!=m.partTextures||
           !m.model->meshes||m.model->meshes->partCount!=1||!m.model->meshes->parts||!m.model->meshes->entry||m.model->meshes->parts->triangles!=2||
           m.model->meshes->parts->firstIndex!=0||m.model->meshes->parts->partTextureIndex!=0)return false;
        const auto& sphere=m.model->meshes->sphere;
        if(sphere.x||sphere.y||sphere.z||sphere.w!=4.f)return false;
        slots[i]=g_textureSlots.getTexIndex(key);
        if(slots[i]<0||unsigned(slots[i])>=g_textureCount||!g_textures||!g_textures[slots[i]]||
           m.model->GetPartTexture(0)!=slots[i]||slots[i]==g_textureSlots.getTexIndex(0xD2000001)||slots[i]==g_textureSlots.getTexIndex(0xD2000002))return false;
        D3DSURFACE_DESC d{};D3DTexture_GetLevelDesc(g_textures[slots[i]],0,&d);
        if(d.Width!=4||d.Height!=4)return false;
    }
    const auto* far=stage->drawList;const auto* near=far->next;
    // The read-only list must really be sorted by stock four radix passes.
    if(slots[0]==slots[1]||stage->models[2].model==stage->models[3].model||
       far->object!=&objects[3]||near->object!=&objects[2]||far->depth<=near->depth||far->key<=near->key||
       far->key!=sort_key(far->depth)||near->key!=sort_key(near->depth)||
       std::abs(far->depth-expectedDepth[1])>.02f||std::abs(near->depth-expectedDepth[0])>.02f)return false;
    char line[240];
    std::snprintf(line,sizeof line,"JET2_LIVE_SORTED ORDER: frame=%lu serial=%llu first=3 depth=%.9f key=%08x offset=%.3f slot=%d second=2 depth=%.9f key=%08x offset=%.3f slot=%d",
        frame,static_cast<unsigned long long>(serial),far->depth,unsigned(far->key),far->object->stage1VOffset,slots[1],
        near->depth,unsigned(near->key),near->object->stage1VOffset,slots[0]);jet2_core_log(line);
    Result r{};const bool ok=mask(pixels,layers,r);
    std::snprintf(line,sizeof line,"JET2_LIVE_SORTED PIXELS: near=%u far=%u overlap=%u errors=%u outside=%u minDepthGap=%.6f",
        r.nearOnly,r.farOnly,r.overlap,r.errors,r.outside,r.minGap);jet2_core_log(line);
    if(ok)jet2_core_log("JET2_LIVE_SORTED PASS: original StageBin far before near, actual BC2 blending and geometry");
    return ok;
}
}
