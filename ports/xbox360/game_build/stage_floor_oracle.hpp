#pragma once
#include "JSRF/Stage/CSysColiManager.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include <cstdio>
extern "C" void jet2_core_log(const char*);
// Interroga solo i collider registrati da CStage dopo il tick setup3.
inline bool Jet2CheckLoadedStageFloor(StageBin* stage) {
    auto& cm=g_collisionManager;
    auto fail=[](const char* check,unsigned ray=0,unsigned count=0){
        char msg[128];
        std::snprintf(msg,sizeof msg,"JET2_STAGE_FLOOR DIAG check=%s ray=%u count=%u",check,ray,count);
        jet2_core_log(msg);
        return false;
    };
    if(!stage||!cm.collisionsEntries||cm.collisionsEntries->next||cm.queries||
       cm.collisionsEntries->header!=reinterpret_cast<Collisions*>(stage->GetCollisions()))return fail("registro");
    auto* col=cm.collisionsEntries->header;
    if(col->groupCnt!=1||!col->groups||col->groups[0].modelCnt!=1||!col->groups[0].models||
       col->groups[0].models[0].vertexCnt!=4||col->groups[0].models[0].triangleCnt!=2)return fail("modello");
    CollisionQuery q{};
    // A real per-frame query anchored to the loaded stage, no mock results.
    // On every exit clear the stack-backed query before the next game tick.
    struct ResetQuery { CSysColiManager& cm; ~ResetQuery(){cm.reset();} } reset{cm};
    D3DVECTOR pos={0,0,0};
    cm.makeAABB(&q.bounds,&pos,1,10.0f);
    q.mask=0x73F7;
    cm.addQuery(&q,-1);
    cm.QueryStage();
    if(q.results.stageResultCnt!=2||!q.results.stageResults||
       q.results.stageGrindPathResultCnt)return fail("candidati",0,q.results.stageResultCnt);
    struct Ray {D3DVECTOR from,to;UINT mask;bool hit;};
    Ray rays[]={{{-2,2,2},{-2,-1,2},0x3293,true},
                {{2,2,-2},{2,-1,-2},0x40,true},
                {{9,2,0},{9,-1,0},0x3293,false},
                {{2,-1,-2},{2,2,-2},0x40,false},
                {{2,2,-2},{2,-1,-2},0x2,false}};
    unsigned index=0;
    for(auto& ray:rays) {
        ++index;
        SegmentHits hits{};
        if((cm.TraceSegment(&q.results,&ray.from,&ray.to,&hits,ray.mask,-1)!=0)!=ray.hit)return fail("segmento",index,hits.stageCnt);
        if(!ray.hit)continue;
        void* nearest=nullptr;
        if(hits.stageCnt!=1||hits.objectCnt||cm.NearestContact(&hits,&nearest)||!nearest)return fail("contatto",index,hits.stageCnt);
        const auto* hit=static_cast<SegmentStageHit*>(nearest);
        if(hit->point.x!=ray.from.x||hit->point.z!=ray.from.z||
           !(hit->point.y>-0.0001f&&hit->point.y<0.0001f)||
           !(hit->normal.y>0.99f&&hit->normal.y<1.01f)||
           !(hit->distance>1.99f&&hit->distance<2.01f)||hit->flags!=0x41||hit->attribute)return fail("geometria",index,hit->flags);
    }
    return true;
}
