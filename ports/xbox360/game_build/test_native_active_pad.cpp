// Test host sanitizzato di PadHost::readInput reale in staging PPC32.
// CMusashi::ReadControllers è il solo confine dati simulato; XAM fisico
// e CPlayerInput completo saranno esercitati dal successivo gate story.
#include "JSRF/Input/PadHost.hpp"
#include "native_pad_select.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
using namespace jet2::xbox360;
CMusashi* g_lpMusashi=nullptr;
CMusashi::CMusashi():controllers{},connectedMask(0){}
CMusashi::~CMusashi()=default;
void CMusashi::ReadControllers(){}
float FSqrt(float x){return std::sqrt(x);}
int xyToAngle(float x,float y){return int(std::atan2(x,y)*65536.f/(2*3.14159265358979323846f));}
static bool equal(const Inputs& a,const Inputs& b){return std::memcmp(&a,&b,sizeof a)==0;}
int main(){
    static_assert(sizeof(Inputs)==0x40);
    CMusashi input;g_lpMusashi=&input;
    for(auto& p:input.controllers)p.hat=-1;
    input.connectedMask=0xF;
    UINT originalMap[8]={0,1,2,3,4,0,0,0};
    InitInputs();readInput(); // arm i quattro pad con il percorso reale
    for(unsigned i=0;i<4;++i){
        input.controllers[i].lStickX=int(4500+i*1200);
        input.controllers[i].lStickY=-int(3000+i*700);
        input.controllers[i].rStickX=int(i*1500);
        input.controllers[i].buttonsA=(i+1)*0x80;
        input.controllers[i].hat=int(i*9000);
    }
    for(unsigned active=0;active<4;++active){
        g_activeController=active;readInput();
        assert(equal(g_activeControllerInput,g_inputs[active]));
        assert(SelectPlayerPad(g_inputs,g_activeControllerInput,originalMap,4)==&g_activeControllerInput);
        assert(equal(*SelectPlayerPad(g_inputs,g_activeControllerInput,originalMap,4),g_inputs[active]));
        assert(SelectRumblePort(4u,active)==int(active));
        for(int p=0;p<4;++p){assert(SelectPlayerPad(g_inputs,g_activeControllerInput,originalMap,p)==&g_inputs[p]);assert(SelectRumblePort(unsigned(p),active)==p);}
        for(int p=5;p<8;++p)assert(SelectPlayerPad(g_inputs,g_activeControllerInput,originalMap,p)==&g_inputs[0]);
        assert(g_inputs[active].connected&&g_inputs[active].lStickX>0.4f);
    }
    // La copia attiva deve rappresentare l'ultima lettura, non un alias
    // della porta fisica: cambia input dopo readInput e non deve mutare.
    const Inputs before=g_activeControllerInput;
    g_inputs[3].lStickX=0;
    assert(equal(before,g_activeControllerInput)&&g_activeControllerInput.lStickX!=0);
    for(UINT invalid:{4u,8u,0xFFFFFFFFu}){
        g_activeController=invalid;readInput();assert(equal(g_activeControllerInput,Inputs{}));
        assert(SelectRumblePort(4u,invalid)==-1);
    }
    for(int invalid:{-2,-1,8,2147483647})assert(!SelectPlayerPad(g_inputs,g_activeControllerInput,originalMap,invalid));
    originalMap[0]=255;assert(!SelectPlayerPad(g_inputs,g_activeControllerInput,originalMap,0));
    assert(SelectRumblePort(5u,0u)==-1&&SelectRumblePort(0xFFFFFFFFu,0u)==-1);
    assert(equal(SnapshotActivePad(g_inputs,-1),Inputs{}));
    std::puts("JET2_NATIVE_ACTIVE_PAD_HOST PASS: actual PadHost snapshot, all four ports, logical4 and rumble routing, invalid guards");
}
