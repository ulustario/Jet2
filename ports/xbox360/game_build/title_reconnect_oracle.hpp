#pragma once
#include "JSRF/Menu/MissionStartWindow.hpp"
#include "JSRF/Hud/Timer.hpp"
#include "JSRF/Mission/MissionOverlay.hpp"
extern "C" int TitleReconnectSet(int);
extern "C" int TitleReconnectConnected();
namespace jet2_title_reconnect {
constexpr unsigned resumeFlag=0x1B0;
inline bool resumed(){return g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_MISSION,resumeFlag)!=0;}
inline bool fixture_ready(){
 const char expected[]="JET2_TITLE_RECONNECT_FIXTURE_V1\n";char got[sizeof expected]{};
 FILE* f=std::fopen("game:/fixture/synthetic_title_reconnect.id","rb");if(!f)return false;
 bool ok=std::fread(got,1,sizeof expected,f)==sizeof(expected)-1&&!std::memcmp(got,expected,sizeof expected-1);std::fclose(f);return ok;
}
inline bool commands(CMission* m){
 auto* b=m->bin;auto* c=static_cast<const Cmd*>(b->immediateCmds.offset.p);
 return b&&!b->multipleControllers&&b->resources.count==1&&b->immediateCmds.count==1&&c&&c->header.opcode==239&&c->args[7].i==1&&!c->args[8].i;
}
struct Observation {
 unsigned phase=0,opened=0,disconnected=0,restored=0,press=0,closed=0;
 CMissionStartWindow* owner=nullptr;CMessageBox* message=nullptr;eACTID mapID=eACTID_NOTINDEXED;
 void marker(const char* name,unsigned tick){char line[170];std::snprintf(line,sizeof line,"JET2_RECONNECT %s tick=%u packet=%u boundary=%d tracker=%u",name,tick,TitleMenuPadPacket(),TitleReconnectConnected(),unsigned(!!g_inputs[2].connected));jet2_core_log(line);}
 const char* inspect(CMission* mission,unsigned tick){
   auto* w=static_cast<CMissionStartWindow*>(g_lpActMan->GetAction(eACTID_MISSIONSTARTWINDOW));
   auto* box=static_cast<CMessageBox*>(g_lpActMan->GetAction(eACTID_MESSAGEBOX));
   auto* overlay=g_lpActMan->GetAction(eACTID_MISSIONOVERLAY);
   const auto& p=g_inputs[2];
   if(g_activeController!=2||g_inputs[0].connected||g_inputs[1].connected||g_inputs[3].connected)return "reconnect physical ownership";
   if(phase<7&&resumed())return "reconnect script advanced before window close";
   if(!phase){
      if(!w)return nullptr;
      if(w->state==0)return nullptr;
      if(w->state!=1||w->getParentAction()!=overlay||!p.connected||box||mission->nextSwitcherFunction!=0x3D||!FileCheck(eFILETYPE_SPRNORM,0)||
         !w->cornersAnim||w->cornersAnim->frames!=2||!w->background||!w->corners||!w->noiseTop||!w->noiseBottom||w->confirmFlags)return "reconnect real window setup";
      if(w->corners!=FileGet(eFILETYPE_SPRNORM,0,1,0x6B)||w->background!=FileGet(eFILETYPE_SPRNORM,0,1,0x80)||
         w->noiseTop!=FileGet(eFILETYPE_SPRNORM,0,1,3)||w->noiseBottom!=FileGet(eFILETYPE_SPRNORM,0,1,4)||
         w->cornersAnim!=FileGet(eFILETYPE_SPRNORM,0,2,0x12)||w->settings!=&mission->pauseOptions)return "reconnect exact resource ownership";
      unsigned registrations=0;for(auto* r=g_ResourceManager.m_lpFront;r;r=r->lpNext)if(r->resType==eFILETYPE_SPRNORM&&r->dwResId==0)++registrations;
      if(registrations!=1)return "reconnect original resource registration";
      owner=w;mapID=w->childId;opened=tick;phase=1;marker("OPEN",tick);
      return nullptr;
   }
   if(phase<=5&&(!w||w!=owner||!g_lpActMan->GetAction(mapID)||mission->nextSwitcherFunction!=0x3D))return "reconnect window/map lifetime";
   if(phase==1){
      if(w->state!=1||!p.connected||box)return "reconnect neutral before disconnect";
      if(tick==opened+3){if(!TitleReconnectSet(0))return "XAM disconnect queue";phase=2;marker("QUEUE_OFF",tick);}
   }else if(phase==2){
      if(!p.connected){
        if(w->state!=3||w->previousState!=1||!box||box->controller!=2||box->flags!=0x200000||box->timeout!=-1||box->getParentAction()!=g_lpActMan->GetAction(eACTID_ACTSEQUENCE))return "actual reconnect message and state3";
        message=box;disconnected=tick;phase=3;marker("OFF_MESSAGE",tick);
      }else if(w->state!=1||box||tick>opened+6)return "disconnect tracker timeout";
   }else if(phase==3){
      if(p.connected||w->state!=3||box!=message||box->state!=1)return "unplugged window/message retained";
      if(tick==disconnected+5){if(!TitleReconnectSet(1))return "XAM reconnect queue";phase=4;marker("QUEUE_ON",tick);}
   }else if(phase==4){
      if(!p.connected){if(!box||box!=message||w->state!=3)return "message lost before reconnect";}
      else if(!box&&w->state==1){restored=tick;phase=5;marker("RESTORED",tick);}
      else if(w->state!=3)return "bad reconnect transition";
      if(tick>disconnected+10)return "reconnect timeout";
   }else if(phase==5){
      if(!p.connected||box||w->state!=1||p.pressedButtonMask||p.heldButtonMask)return "reconnect not neutral";
      if(tick==restored+3){if(!TitleMenuPadSet(1))return "fresh Start queue";phase=6;marker("QUEUE_START",tick);}
   }else if(phase==6){
      if(!w||w!=owner||box||!p.connected)return "fresh Start window ownership";
      if(w->state==4){if(!(p.pressedButtonMask&1)||!TitleMenuPadSet(0))return "fresh Start edge";press=tick;phase=7;marker("CLOSE_EDGE",tick);}
      else if(w->state!=1||tick>restored+6)return "fresh Start timeout";
   }else if(phase==7){
      if(!w&&resumed()){closed=tick;phase=8;marker("RESUMED",tick);}
      else if(tick>press+5)return "original window/script resume timeout";
   }else if(phase==8){
      if(w||box||g_lpActMan->GetAction(mapID)||!resumed()||(tick>closed+1&&(g_lpActMan->m_bCoveredPause||g_lpActMan->m_bUncoveredPause)))return "reconnect stock pause cleanup";
   }
   return nullptr;
 }
 bool complete()const{return phase==8&&closed>press&&press>restored&&restored>disconnected;}
};
}
