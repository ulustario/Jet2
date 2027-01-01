// Solo confine hardware XAM, esclusivamente nel nuovo XEX con --wrap.
// Solo pad2 connesso neutro dal boot; gli altri assenti. Niente scritture g_inputs.
// Non include XTL (HANDLE e ABI sono dell'SDK).
#include <xsdk/kernel.h>
#include <cstdint>
#include <cstring>

namespace {
INPUT_STATE pad{};
unsigned reads=0;
bool connected=true;
}
extern "C" {
int TitleMenuPadSet(unsigned action){
    uint16_t buttons=0;
    switch(action){
    case 0:break;
    case 1:buttons=INPUT_GAMEPAD_START;break;
    case 2:buttons=INPUT_GAMEPAD_DPAD_DOWN;break;
    case 3:buttons=INPUT_GAMEPAD_DPAD_UP;break;
    default:return 0;
    }
    if(buttons!=pad.gamepad.buttons){pad.gamepad.buttons=buttons;++pad.packet_number;}
    return 1;
}
int TitleReconnectConnected(){return connected;}
int TitleReconnectSet(int value){if(value!=0&&value!=1)return 0; if(connected!=bool(value)){connected=bool(value);++pad.packet_number;}return 1;}
int TitleLivePadStick(int value){
    if(value!=0&&value!=24576)return 0;
    if(pad.gamepad.thumb_ly!=value){pad.gamepad.thumb_ly=static_cast<int16_t>(value);++pad.packet_number;}
    return 1;
}
int TitleLivePadRawLY(){return pad.gamepad.thumb_ly;}
unsigned TitleMenuPadReads(){return reads;}
unsigned TitleMenuPadButtons(){return pad.gamepad.buttons;}
unsigned TitleMenuPadPacket(){return pad.packet_number;}
uint32_t __wrap_XamInputGetState(uint32_t user,uint32_t,INPUT_STATE* state){
    if(user>=4||!state)return ERROR_INVALID_PARAMETER;
    std::memset(state,0,sizeof *state);
    if(user!=2)return ERROR_DEVICE_NOT_CONNECTED;
    ++reads;if(!connected)return ERROR_DEVICE_NOT_CONNECTED;*state=pad;return ERROR_SUCCESS;
}
uint32_t __wrap_XamInputSetState(uint32_t user,uint32_t,const INPUT_VIBRATION* vibration){
    if(user>=4||!vibration)return ERROR_INVALID_PARAMETER;
    return user!=2||!connected?ERROR_DEVICE_NOT_CONNECTED:ERROR_SUCCESS;
}
}
