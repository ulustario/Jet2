#pragma once
// Osservatore separato: chiamato dopo RunFrame e dopo l'oracolo movimento.
// Nessuna scrittura di flag, posizione, input, regione o hit.
#include "JSRF/Stage/PlaneRegionManager.hpp"
namespace jet2_title_objective {
constexpr unsigned createdFlag=0x1B8,hitFlag=0x1B9,freedFlag=0x1BA;
inline bool fixture_ready(){
 const char expected[]="JET2_TITLE_OBJECTIVE_FIXTURE_V1\n";char got[sizeof expected]{};
 FILE* f=std::fopen("game:/fixture/synthetic_title_objective.id","rb");if(!f)return false;
 bool ok=std::fread(got,1,sizeof expected,f)==sizeof(expected)-1&&!std::memcmp(got,expected,sizeof expected-1);std::fclose(f);return ok;
}
inline bool flag(unsigned f){return g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_MISSION,f)!=0;}
struct Observation {
 PlaneRegion* region=nullptr;
 bool sawCreate=false,sawCross=false,sawHit=false,sawFree=false;
 unsigned crossSample=0,hitSample=0,createdTick=0;
 float previousZ=-1.f;
 const char* inspect(CMission* m,CPlayer* player,unsigned sample,unsigned tick){
   if(!m||!m->bin||m->bin->planeRegions.count!=1)return "objective actual allocated table";
   if(sawFree&&!m->planeRegionsAllocated)return g_PlaneRegionManager.regions?"objective late region leak":nullptr;
   if(!m->planeRegionsAllocated)return "objective actual allocated table";
   auto* r=reinterpret_cast<PlaneRegion*>(static_cast<uintptr_t>(m->planeRegionsAllocated[0]));
   if(!sawCreate){
      if(!flag(createdFlag)){if(r||flag(hitFlag)||flag(freedFlag))return "objective premature region";return nullptr;}
      if(!r||g_PlaneRegionManager.regions!=r||r->next||r->a.normal.z>-.99f||r->b.normal.z>-.99f||
         std::abs(r->a.distance-.25f)>.001f||flag(hitFlag)||flag(freedFlag))return "objective exact stock region";
      sawCreate=true;region=r;createdTick=tick;
      jet2_core_log("JET2_OBJECTIVE CREATE: original CMD92, single region normal -Z");
      // AddPlaneRegion does not initialize hits until the next TestMembers.
      return nullptr;
   }
   if(flag(freedFlag)){
      if(!sawHit||r||g_PlaneRegionManager.regions||g_PlaneRegionManager.regionsTail!=&g_PlaneRegionManager.regions)return "objective original CMD93 cleanup";
      if(!sawFree){sawFree=true;jet2_core_log("JET2_OBJECTIVE FREE: original CMD93 region removed after listener");}
      return nullptr;
   }
   if(!r||r!=region||g_PlaneRegionManager.regions!=r||r->next||tick<=createdTick)return "objective region identity";
   if(!player)return flag(hitFlag)||r->hitCount?"objective premature hit without player":nullptr;
   if(g_PlaneRegionManager.members!=player->planeRegionMember||player->planeRegionMember->next||player->planeRegionMember->controllerIndex!=0)return "objective actual member";
   const float z=player->position.z;
   if(!sawCross&&previousZ<-.25f&&z>=-.25f){
       if(sample!=11)return "objective unexpected measured crossing sample";
       sawCross=true;crossSample=sample;
       char line[150];std::snprintf(line,sizeof line,"JET2_OBJECTIVE CROSS sample=%u previousZ=%d z=%d",sample,int(previousZ*1000000.f),int(z*1000000.f));jet2_core_log(line);
   }
   previousZ=z;
   if(r->hitCount){
      if(!sawCross||sawHit||r->hitCount!=1||r->hits!=g_PlaneRegionManager.buffer||r->hits[0].controllerIndex!=0||
         sample!=crossSample+2||!flag(hitFlag))return "objective actual hit/listener timing";
      sawHit=true;hitSample=sample;
      char line[120];std::snprintf(line,sizeof line,"JET2_OBJECTIVE LISTENER: actual opcode1 controller0 hit sample=%u",sample);jet2_core_log(line);
   }
   if(flag(hitFlag)!=sawHit)return "objective listener flag without hit";
   return nullptr;
 }
 bool complete()const{return sawCreate&&sawCross&&sawHit&&sawFree&&hitSample==crossSample+2;}
};
}
