"""Aggancia i draw reali originali senza importare il launcher desktop.

Applicare a JSRF/Event/Action.cpp e ActMan.cpp nello staging nativo (non desktop).
"""
import re

_SCOPE = """
extern CActBase* g_nativeDrawAction;
namespace {
struct NativeDrawScope {
    CActBase* previous;
    explicit NativeDrawScope(CActBase* action):previous(g_nativeDrawAction){g_nativeDrawAction=action;}
    ~NativeDrawScope(){g_nativeDrawAction=previous;}
};
}
"""

_FLOW = r"""
// Stato letto dai tipi originali, non dal layout x64 del launcher.
CActBase* g_nativeDrawAction=nullptr;
extern "C" int HostCurrentDrawAction(void** vtable) {
    CActBase* action=g_nativeDrawAction;
    if(vtable) {
        *vtable=nullptr;
        if(action)memcpy(vtable,action,sizeof(void*));
    }
    return action?int(action->m_ActID):-1;
}
extern "C" void* HostDrawActionObject(void){return g_nativeDrawAction;}

extern "C" int HostPlayerViews(void) {
    int views=0;
    for(unsigned id=eACTID_PLAYERCAMERA_MIN;g_lpActMan&&id<=eACTID_PLAYERCAMERA_MAX;++id)
        if(g_lpActMan->GetAction(eACTID(id)))++views;
    return views;
}
bool HostStageUp(){return HostPlayerViews()!=0;}
bool HostPlaying(){
    if(!g_lpActMan||!HostStageUp())return false;
    const eACTID menus[]={eACTID_ROBOYMENUFULL,eACTID_CHARACTERSELECT,eACTID_SAVEMENU,
        eACTID_GRAFFITIMENU,eACTID_VERSUSMENU,eACTID_PAUSESCREEN,
        eACTID_TITLESCREENHOST,eACTID_TITLESCREEN};
    for(auto id:menus)if(g_lpActMan->GetAction(id))return false;
    return true;
}
namespace {
CActSequence* NativeSequence(){
    return g_lpActMan?static_cast<CActSequence*>(g_lpActMan->GetAction(eACTID_ACTSEQUENCE)):nullptr;
}
}
int HostFlowState(){
    if(!g_lpActMan)return -1;
    auto* seq=NativeSequence();
    const int method=seq?int(seq->m_NextMethod):-1;
    return method*2+(HostPlaying()?1:0);
}
extern "C" int HostInStory(void){
    auto* seq=NativeSequence();
    return seq&&seq->m_NextMethod>=eSEQUENCE_PrepareStoryOrVsMission;
}
extern "C" int HostAtTitle(void){
    auto* seq=NativeSequence();
    return !seq||seq->m_NextMethod<eSEQUENCE_LoadFullRoboyMenu;
}
extern double HostGameSeconds();
extern void HostLog(const char*,...);
extern "C" double HostLoadMenuSeconds(void){
    static double up=-1;
    auto* seq=NativeSequence();
    if(up<0&&seq&&g_lpActMan->GetAction(eACTID_SAVEMENU)&&
       seq->m_NextMethod==eSEQUENCE_WaitEndLoadGameMenu) {
        up=HostGameSeconds();
        HostLog("the Load Game menu is up at %.2f s",up);
    }
    return up;
}
// Snapshot sul medesimo render/game thread, senza I/O né modifiche ai tick.
// Valori logici, non indirizzi; leggibili anche prima dell'init.
void HostWhere(int* chapter,int* mission,int* character){
    if(chapter)*chapter=g_lpActMan?int(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER)):0;
    if(mission)*mission=g_lpActMan?int(g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34)):0;
    if(character)*character=g_lpActMan?int(g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1)):0;
}
void HostLogWhere(){
    static int lastFlow=-2,lastChapter=-1,lastMission=-1,lastCharacter=-1;
    const int flow=HostFlowState();
    int chapter,mission,character;
    HostWhere(&chapter,&mission,&character);
    if(flow==lastFlow&&chapter==lastChapter&&mission==lastMission&&character==lastCharacter)return;
    lastFlow=flow;lastChapter=chapter;lastMission=mission;lastCharacter=character;
    HostLog("where: step %d, %s; chapter %d mission %d character %d",
        flow<0?-1:flow/2,flow>=0&&(flow&1)?"playing":"no play",chapter,mission,character);
}
"""

def apply_render_flow_fixups(path, text):
    name=str(path).replace("\\","/")
    if name.endswith("/JSRF/Event/Action.cpp") or name=="JSRF/Event/Action.cpp":
        marker='#include "Action.hpp"'
        if text.count(marker)!=1: raise RuntimeError("Action header anchor")
        text=text.replace(marker,marker+"\n"+_SCOPE,1)
        # Come l'overlay desktop, ma copre tutti i cinque modi originali.
        pattern=r"lpAct->DrawList(Default|Event|CoveredPause|FreezeCam|UncoveredPause)\((drawArg1|drawArg2|0)\);"
        text,count=re.subn(pattern,lambda m:"{ NativeDrawScope scope(lpAct); "+m.group()+" }",text)
        if count!=35: raise RuntimeError(f"Action draw anchor count {count}")
        return text+"\n"+_FLOW
    if name.endswith("/JSRF/Event/ActMan.cpp") or name=="JSRF/Event/ActMan.cpp":
        marker='#include "Action.hpp"'
        if text.count(marker)!=1: raise RuntimeError("ActMan header anchor")
        text=text.replace(marker,marker+"\n"+_SCOPE,1)
        marker="static inline void drawListByMode(CActMan * lpMan, CActBase * lpAct, unsigned phase) {"
        if text.count(marker)!=1: raise RuntimeError("ActMan drawListByMode anchor")
        text=text.replace(marker,marker+"\n\tNativeDrawScope scope(lpAct);",1)
        # Clock diagnostico separato dai contatori/tempi originali. Un
        # RunFrame che non disegna conta ugualmente il suo tick di logica.
        tick="\tthis->ActionExec();"
        if text.count(tick)!=1: raise RuntimeError("ActMan stock ActionExec anchor")
        text=text.replace(tick,tick+"\n\tHostStockLogicTick();",1)
        return 'extern "C" void HostStockLogicTick(void);\n'+text
    if name.endswith("/JSRF/Menu/CLogoScreen.cpp") or name=="JSRF/Menu/CLogoScreen.cpp":
        # Lo step 14 termina soltanto a fade nero opaco, ma lo step 15
        # marca l'attore per delete al prossimo Exec0. Il draw camera del
        # tick intermedio non ha un logoBuf valido (indice 5, switch 0..4).
        marker="void CLogoScreen::DrawListDefault(unsigned phase) {"
        if text.count(marker)!=1: raise RuntimeError("CLogoScreen terminal draw anchor")
        return text.replace(marker,marker+"\n\tif (this->logoDisplayState == 15) return;",1)
    return text
