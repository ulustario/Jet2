// Esegue i corpi originali di FindPressedController/FindUnpluggedController
// estratti senza modifiche dal risultato reale di native32_core.py.
// Il solo confine host è la tabella degli attori; non è il gameplay guest.
#include "JSRF/Input/PadHost.hpp"
#include "native_pad_select.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
struct CPlayerInput{int controller,state;};
struct MissionBin{UINT multipleControllers;};
struct CMission{MissionBin* bin;};
enum eACTID { eACTID_MISSION=9,eACTID_PLAYERINPUT_MIN=12 };
struct ActorTable {
    CPlayerInput* states[4]{};CMission* mission=nullptr;
    void* GetAction(eACTID id) {
        if(id==eACTID_MISSION)return mission;
        int n=int(id)-eACTID_PLAYERINPUT_MIN;
        return n>=0&&n<4?states[n]:nullptr;
    }
};
static ActorTable actors;static ActorTable* g_lpActMan=&actors;
Inputs g_inputs[4]{};Inputs g_activeControllerInput{};UINT g_activeController=0;
#include "mission_pad_readers.inc"
int main(){
    MissionBin bin{};CMission mission{&bin};actors.mission=&mission;
    CPlayerInput player{4,0};actors.states[0]=&player;
    g_activeController=2;g_inputs[2].connected=1;g_inputs[2].pressedButtonMask=1;
    g_activeControllerInput=g_inputs[2];UINT out=99;
    // Porta0 assente: l'indice logico4 deve usare la copia del pad2.
    assert(FindPressedController(&out)&&out==2);
    out=99;assert(!FindUnpluggedController(&out)&&out==99);
    g_activeControllerInput.connected=0;out=99;
    assert(!FindPressedController(&out)&&out==99);
    assert(FindUnpluggedController(&out)&&out==2);
    player.state=7;out=99;assert(FindUnpluggedController(&out)&&out==2);
    player.state=0xB;out=99;assert(!FindUnpluggedController(&out)&&out==99);
    bin.multipleControllers=1;assert(FindUnpluggedController(&out)&&out==2);
    player.state=1;out=99;assert(!FindUnpluggedController(&out)&&out==99);
    player.state=0;bin.multipleControllers=0;
    for(int p=0;p<4;++p){player.controller=p;g_inputs[p].connected=1;g_inputs[p].pressedButtonMask=1;
        out=99;assert(FindPressedController(&out)&&out==UINT(p));g_inputs[p].connected=0;
        out=99;assert(FindUnpluggedController(&out)&&out==UINT(p));}
    for(int invalid:{-2,-1,5,6,7,8,2147483647}){player.controller=invalid;out=99;
        assert(!FindPressedController(&out)&&!FindUnpluggedController(&out)&&out==99);}
    player.controller=4;g_activeControllerInput.connected=0;g_activeControllerInput.pressedButtonMask=1;
    for(UINT invalid:{4u,8u,0xFFFFFFFFu}){g_activeController=invalid;out=99;
        assert(!FindPressedController(&out)&&!FindUnpluggedController(&out)&&out==99);}
    g_activeController=2;player.controller=-1;CPlayerInput second{3,0};actors.states[1]=&second;
    g_inputs[3].connected=1;g_inputs[3].pressedButtonMask=1;out=99;
    assert(FindPressedController(&out)&&out==3);actors.mission=nullptr;g_inputs[3].connected=0;out=99;
    assert(!FindUnpluggedController(&out)&&out==99);
    std::puts("JET2_NATIVE_MISSION_PAD_HOST PASS: original pressed/unplugged queries, live logical4, four physical routes and invalid guards");
}
