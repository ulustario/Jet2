#pragma once
// Sola osservazione del frame stock appena completato (camera unica, no boost).
#include "JSRF/Event/Action.hpp"
#include "JSRF/Event/CFadeManager.hpp"
#include "MUSASHI/MeshDescription.hpp"
#include "MUSASHI/CBufferEntryList.hpp"
#include "JSRF/Event/PlayerCamera.hpp"
#include "JSRF/Player/CPlayer.hpp"
#include "JSRF/Mission/CPaintModel.hpp"
#include "JSRF/Effect/CLensFlare.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "MUSASHI/MMath.hpp"
#include "live_player_visual_mask.hpp"
#ifdef JET2_SYNTHETIC_TITLE_LIVE_FLOOR
#include "live_floor_oracle.hpp"
#ifdef JET2_SYNTHETIC_TITLE_LIVE_SORTED
#include "live_sorted_oracle.hpp"
#endif
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" bool Jet2ReadStageCapture(std::uint64_t,void*,size_t);
extern "C" void jet2_core_log(const char*);
namespace jet2_live_visual {
inline bool fixture_ready(){
    constexpr char expected[]="JET2_TITLE_LIVE_VISUAL_FIXTURE_V1\n";
    char actual[sizeof expected]{};FILE* f=std::fopen("game:/fixture/synthetic_title_live_visual.id","rb");
    if(!f)return false;const bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::memcmp(actual,expected,sizeof(expected)-1)&&!std::ferror(f);
    #ifdef JET2_SYNTHETIC_TITLE_LIVE_FLOOR
#ifdef JET2_SYNTHETIC_TITLE_LIVE_SORTED
    std::fclose(f);return ok&&jet2_live_floor::fixture_ready()&&jet2_live_sorted::fixture_ready();
#else
    std::fclose(f);return ok&&jet2_live_floor::fixture_ready();
#endif
#else
    std::fclose(f);return ok;
#endif
}
inline const CFadeManager* global_fade(){
    return g_lpActMan?static_cast<const CFadeManager*>(g_lpActMan->GetAction(eACTID_FADEMANAGER)):nullptr;
}
inline bool fade_clear(const PlayerCamera* camera){
    const auto* fade=global_fade();
    if(!fade||!camera||!fade->m_bFadeOver||fade->m_dwCurrentColour||!camera->fadeDone||camera->overlay)return false;
    for(unsigned i=0;i<4;++i)
        if(fade->m_fColour[i]||fade->m_fEndColour[i]||camera->fadeColour[i]||camera->fadeTarget[i])return false;
    return true;
}
inline bool observe(PlayerCamera* camera,CPlayer* player,const uint8_t* pixels){
    if(!fade_clear(camera)||!player||camera->getParentAction()!=player||player->cameraActID!=camera->m_ActID||
       player->modelIndex!=0||!player->modelVisible||player->invisible||player->opacity<1||
       camera->eyeDistance<15||player->boostTimer>0||!g_pMGameGLInterface)return false;
    CLayeredModel* model=player->model(0);
    if(!model||!model->matrices||model->matrixCount!=18||model->drawMode!=5||model->shaderIndex!=0||
       model->stage23Key!=0x102||!model->wholeMesh||model->wholeMesh->partCount!=1)return false;
    const auto& viewport=camera->m_Viewport;
    if(viewport.x1!=0||viewport.y1!=0||viewport.x2!=640||viewport.y2!=480)return false;
    Point tri[3];
    const bool projected=project(model->matrices[0].m,model->matrices[1].m,Tan(camera->cameraFov>>1),
                                 g_pMGameGLInterface->pixelAspect,viewport.x1,viewport.y1,
                                 viewport.x2-viewport.x1,viewport.y2-viewport.y1,tri);
    if(!projected)return false;
    Result r{};const bool ok=mask(pixels,640,480,tri,r);
    char line[256];std::snprintf(line,sizeof line,
        "JET2_LIVE_PLAYER_VISUAL projected=(%.3f,%.3f)(%.3f,%.3f)(%.3f,%.3f) interior=%u errors=%u mark=%u outside=%u",
        tri[0].x,tri[0].y,tri[1].x,tri[1].y,tri[2].x,tri[2].y,r.interior,r.errors,r.marked,r.outside);
    jet2_core_log(line);return ok;
}
inline bool capture(PlayerCamera* camera,CPlayer* player,std::uint64_t serial,unsigned long frame){
    constexpr size_t bytes=640*480*4;auto* raw=static_cast<uint8_t*>(std::malloc(bytes));
    if(!raw)return false;
    bool ok=Jet2ReadStageCapture(serial,raw,bytes);
    if(ok){
        FILE* f=std::fopen("game:/jet2_title_live_visual.ppm","wb");
        if(!f)ok=false;
        else{
            ok=std::fprintf(f,"P6\n640 480\n255\n")>0;
            for(unsigned y=0;y<480&&ok;++y){
                uint8_t row[640*3];for(unsigned x=0;x<640;++x){auto* b=raw+(y*640+x)*4;row[3*x]=b[2];row[3*x+1]=b[1];row[3*x+2]=b[0];}
                ok=std::fwrite(row,1,sizeof row,f)==sizeof row;
            }
            ok=(std::fclose(f)==0)&&ok;
        }
        const bool observed=observe(camera,player,raw);
        ok=ok&&observed;
#ifdef JET2_SYNTHETIC_TITLE_LIVE_FLOOR
        const bool floor=jet2_live_floor::observe(camera,player,raw,serial,frame);
        ok=ok&&floor;
#ifdef JET2_SYNTHETIC_TITLE_LIVE_SORTED
        const bool sorted=jet2_live_sorted::observe(camera,raw,serial,frame);
        ok=ok&&sorted;
#endif
#endif
    }
    std::free(raw);
    if(ok){char line[160];std::snprintf(line,sizeof line,"JET2_LIVE_VISUAL CAPTURE: actual original frame=%lu serial=%llu",frame,static_cast<unsigned long long>(serial));jet2_core_log(line);}
    return ok;
}
}
