#pragma once
// Oracle per un futuro gate setup3, non crea StageBin/CStage sostitutivi.
// Il chiamante deve passare il vero StageBin FileGet e aver lasciato eseguire
// CMissionManager::finishMissionLoad -> CMission::CreateStage.
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Stage/CStageRegions.hpp"
inline bool Jet2CheckLoadedStageVisibility(StageBin* stage) {
    if(!stage || !stage->GetVisuals() || g_stageRegions.visuals!=stage->GetVisuals())return false;
    const auto* v=stage->GetVisuals();
    if(v->count!=1 || !v->regions.p || !v->groups.p)return false;
    const auto* r=static_cast<const StageVisual*>(v->regions.p);
    const auto* g=static_cast<const StageObjectGroup*>(v->groups.p);
    if(r->subCount!=1 || r->visibleCount!=1 || !r->subs.p || !r->visible.p ||
       static_cast<const UINT*>(r->visible.p)[0]!=0 || g->count!=2 || !g->objects.p)return false;
    struct Point { D3DVECTOR pos; bool visible; };
    Point cases[]={{{0,0,0},true},{{5,0,0},true},{{6,0,0},false},
                   {{-5,0,0},true},{{-6,0,0},false},{{11,0,0},false},
                   {{0,0,0},true},{{0,0,11},false}};
    for(auto& c:cases) {
        const int expected=c.visible?0:-1;
        if(g_stageRegions.FindRegion(&c.pos,-1)!=expected ||
           g_stageRegions.FindRegion(&c.pos,0)!=expected)return false;
        g_stageRegions.UpdateVisibleRegions(&c.pos);
        if((g_stageRegions.IsVisible(0)!=0)!=c.visible)return false;
        for(unsigned i=0;i<8;++i)if(g_stageRegions.visible[i]!=(i==0&&c.visible?1u:0u))return false;
    }
    return true;
}
