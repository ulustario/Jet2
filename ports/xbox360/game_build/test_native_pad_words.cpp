// Test del vero PadHost::readInput staged, dati raw di DIJOYSTATE come
// dal confine CInputTracker, non un'assegnazione ai g_inputs del gioco.
#include "JSRF/Input/PadHost.hpp"
#include "native_pad_words.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace jet2::xbox360;
CMusashi* g_lpMusashi=nullptr;
CMusashi::CMusashi():controllers{},connectedMask(0){}
CMusashi::~CMusashi()=default;
void CMusashi::ReadControllers(){} // il test fornisce il record già pollato
float FSqrt(float x){return std::sqrt(x);}
int xyToAngle(float x,float y){return int(std::atan2(x,y)*65536.f/(2*3.14159265358979323846f));}
static void input_bytes(PadState& p,const unsigned char (&bytes)[12]){
    static_assert(offsetof(PadState,buttonsA)==0x30&&offsetof(PadState,buttonsB)==0x34&&offsetof(PadState,buttonsC)==0x38);
    std::memcpy(&p.buttonsA,bytes,sizeof bytes);
}
static bool close(float a,float b){return std::abs(a-b)<0.000002f;}
int main(){
    const unsigned char marker[]={0x12,0x34,0x56,0x78};
    assert(LegacyPadWord(marker)==0x78563412u);
    CMusashi pad;g_lpMusashi=&pad;pad.connectedMask=0x5; // physical 0 and 2 only
    for(auto& p:pad.controllers)p.hat=-1;
    InitInputs();readInput();
    // Original buttons from CGamepad raw DIJOYSTATE: A,B,X,Y,RB,LB,LT,RT,Start,Back,L3,R3.
    constexpr unsigned masks[]={4,8,32,64,16,128,256,512,1,2,1024,2048};
    unsigned char raw[12]{};g_activeController=2;
    for(unsigned i=0;i<12;++i){
        std::memset(raw,0,sizeof raw);raw[i]=i<8?255:128;input_bytes(pad.controllers[2],raw);readInput();
        const auto m=masks[i];const auto& in=g_inputs[2];
        assert(in.connected&&in.downButtonMask==m&&in.pressedButtonMask==m&&in.heldButtonMask==m&&!in.releasedButtonMask);
        assert(!g_inputs[0].downButtonMask&&!g_inputs[1].connected&&!g_inputs[3].connected);
        assert(g_activeControllerInput.pressedButtonMask==m);
        readInput();assert(!in.pressedButtonMask&&in.heldButtonMask==m);
        std::memset(raw,0,sizeof raw);input_bytes(pad.controllers[2],raw);readInput();
        assert(in.releasedButtonMask==m&&!in.downButtonMask&&!in.pressedButtonMask&&!in.heldButtonMask);
    }
    // Analog trigger bytes are raw magnitudes; only bit7 contributes down.
    raw[6]=0x7F;raw[7]=0xFE;input_bytes(pad.controllers[2],raw);readInput();
    assert(g_inputs[2].downButtonMask==512&&close(g_inputs[2].lTrigger,127.f/255.f)&&close(g_inputs[2].rTrigger,254.f/255.f));
    // No endian conversion of native analog words or native hat.
    std::memset(raw,0,sizeof raw);input_bytes(pad.controllers[2],raw);
    pad.controllers[2].lStickX=4500;pad.controllers[2].lStickY=-7500;pad.controllers[2].rStickX=-1234;pad.controllers[2].rStickY=2345;
    for(unsigned j=0;j<4;++j){pad.controllers[2].hat=int(j*9000);readInput();
        constexpr unsigned d[]={0x1000,0x8000,0x2000,0x4000};assert(g_inputs[2].downButtonMask==d[j]);
        assert(close(g_inputs[2].lStickX,.45f)&&close(g_inputs[2].lStickY,-.75f)&&close(g_inputs[2].rStickX1,-.1234f)&&close(g_inputs[2].rStickY1,.2345f));}
    std::puts("JET2_NATIVE_PAD_WORDS_HOST PASS: actual PadHost 12 raw button bytes, press/hold/release, analog triggers, native axes/POV and physical ports");
}
