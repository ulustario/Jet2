// Solo dispositivo di ingresso sintetico: chiamate XAM sostituite al link.
// Non include XTL, che ha HANDLE e tipi Windows distinti da xsdk.
#include <xsdk/kernel.h>
#include <cstdint>
#include <cstring>

namespace {
struct Port {
    bool connected=false;
    INPUT_STATE state{};
    unsigned reads=0,calls=0,left=0,right=0;
};
Port ports[4]{};
}
extern "C" {
void LegacyFixtureReset() { for(auto& p:ports)p=Port{}; }
void LegacyFixtureConnect(unsigned idx,int connected) {
    if(idx>=4)return;
    const unsigned reads=ports[idx].reads,calls=ports[idx].calls,left=ports[idx].left,right=ports[idx].right;
    ports[idx]=Port{};
    ports[idx].connected=connected!=0;
    ports[idx].reads=reads;ports[idx].calls=calls;ports[idx].left=left;ports[idx].right=right;
}
void LegacyFixtureMotion(unsigned idx) {
    if(idx>=4)return;
    auto& s=ports[idx].state;
    ++s.packet_number;
    s.gamepad.buttons=INPUT_GAMEPAD_A|INPUT_GAMEPAD_LEFT_SHOULDER|INPUT_GAMEPAD_RIGHT_SHOULDER|
        INPUT_GAMEPAD_START|INPUT_GAMEPAD_DPAD_UP|INPUT_GAMEPAD_DPAD_RIGHT;
    s.gamepad.left_trigger=255;
    s.gamepad.right_trigger=30;
    s.gamepad.thumb_lx=32767;
    s.gamepad.thumb_ly=0;
    s.gamepad.thumb_rx=0;
    s.gamepad.thumb_ry=-32767;
}
void LegacyFixtureRumble(unsigned idx,unsigned* calls,unsigned* left,unsigned* right) {
    if(idx>=4)return;
    *calls=ports[idx].calls;*left=ports[idx].left;*right=ports[idx].right;
}
unsigned LegacyFixtureReads(unsigned idx) {return idx<4?ports[idx].reads:0;}
uint32_t __wrap_XamInputGetState(uint32_t user,uint32_t,INPUT_STATE* state) {
    if(user>=4 || !state)return ERROR_INVALID_PARAMETER;
    auto& p=ports[user];++p.reads;
    std::memset(state,0,sizeof *state);
    if(!p.connected)return ERROR_DEVICE_NOT_CONNECTED;
    *state=p.state;return ERROR_SUCCESS;
}
uint32_t __wrap_XamInputSetState(uint32_t user,uint32_t,const INPUT_VIBRATION* vibration) {
    if(user>=4 || !vibration)return ERROR_INVALID_PARAMETER;
    auto& p=ports[user];
    ++p.calls;p.left=vibration->left_motor_speed;p.right=vibration->right_motor_speed;
    return p.connected?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED;
}
}
