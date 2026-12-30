// XAM e SDL sono le sole superfici hardware emulate nel test host.
#include <xsdk/kernel.h>
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../../../host/posix/sys.h"
#include <cassert>

static bool connected[4]{};
static INPUT_VIBRATION last[4]{};
static uint32_t version=0;

void sys::Start() {}
extern "C" void SDLCALL SDL_SetMainReady(void) {}
extern "C" uint32_t XamInputGetState(uint32_t port,uint32_t flags,INPUT_STATE* out) {
    assert(port<4 && flags==0);
    if(!connected[port]) return 1;
    *out={0,{uint16_t(INPUT_GAMEPAD_A|INPUT_GAMEPAD_RIGHT_SHOULDER|INPUT_GAMEPAD_DPAD_UP|INPUT_GAMEPAD_START),
        85,uint8_t(86+version),-32768,0,0,-32768}};
    return ERROR_SUCCESS;
}
extern "C" uint32_t XamInputSetState(uint32_t port,uint32_t flags,const INPUT_VIBRATION* v) {
    assert(port<4 && flags==0);
    if(!connected[port]) return 1;
    last[port]=*v;return ERROR_SUCCESS;
}
extern "C" void MockPadConnected(int port,bool on) { connected[port]=on; }
extern "C" void MockPadAdvance() { ++version; }
extern "C" void MockPadRumble(int port,uint16_t* left,uint16_t* right) {
    *left=last[port].left_motor_speed;*right=last[port].right_motor_speed;
}
