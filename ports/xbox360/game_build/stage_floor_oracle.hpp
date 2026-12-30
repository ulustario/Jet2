#pragma once
#include "JSRF/Stage/CSysColiManager.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
// Actual CStage::Exec0Default has registered these exact native colliders.
// Query only after real setup3 tick; no manually created collision objects.
inline bool Jet2CheckLoadedStageFloor(StageBin* stage) {
    auto& cm=g_collisionManager;
    if(!stage||!cm.collisionsEntries||cm.collisionsEntries->next||cm.queries||
       cm.collisionsEntries->header!=reinterpret_cast<Collisions*>(stage->GetCollisions()))return false;
    auto* col=cm.collisionsEntries->header;
    if(col->groupCnt!=1||!col->groups||col->groups[0].modelCnt!=1||!col->groups[0].models||
       col->groups[0].models[0].vertexCnt!=4||col->groups[0].models[0].triangleCnt!=2)return false;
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
       q.results.stageGrindPathResultCnt)return false;
    struct Ray {D3DVECTOR from,to;UINT mask;bool hit;};
    Ray rays[]={{{-2,2,2},{-2,-1,2},0x3293,true},
                {{2,2,-2},{2,-1,-2},0x40,true},
                {{9,2,0},{9,-1,0},0x3293,false},
                {{2,-1,-2},{2,2,-2},0x40,false},
                {{2,2,-2},{2,-1,-2},0x2,false}};
    for(auto& ray:rays) {
        SegmentHits hits{};
        if((cm.TraceSegment(&q.results,&ray.from,&ray.to,&hits,ray.mask,-1)!=0)!=ray.hit)return false;
        if(!ray.hit)continue;
        void* nearest=nullptr;
        if(hits.stageCnt!=1||hits.objectCnt||cm.NearestContact(&hits,&nearest)||!nearest)return false;
        const auto* hit=static_cast<SegmentStageHit*>(nearest);
        if(hit->point.x!=ray.from.x||hit->point.z!=ray.from.z||
           !(hit->point.y>-0.0001f&&hit->point.y<0.0001f)||
           !(hit->normal.y>0.99f&&hit->normal.y<1.01f)||
           !(hit->distance>1.99f&&hit->distance<2.01f)||hit->flags!=0x41||hit->attribute)return false;
    }
    return true;
}
