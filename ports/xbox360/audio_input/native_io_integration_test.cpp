// Test d'integrazione delle API host Xbox 360, con chiamate SDK ed SDL simulate.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../../../host/pad_state.h"
#include "../../../host/posix/sys.h"
#include "native_io.hpp"
#include <xsdk/thread.h>
#include <cassert>
#include <cstdio>

extern "C" int HostTouchShown(void);
extern "C" float HostKeyboard(void);

static int starts=0, main_ready=0, priorities=0;
static uint32_t state_calls=0, rumble_calls=0, got_port=99;
static bool connected[4]={false,false,true,false};
static INPUT_VIBRATION last_rumble[4]{};
static XsdkAudioSpeakers speaker_cfg=XSDK_AUDIO_SPEAKERS_STEREO;
static NTSTATUS speaker_status=0;

void sys::Start() { ++starts; }
extern "C" void SDLCALL SDL_SetMainReady(void) { ++main_ready; }
extern "C" uint32_t XamInputGetState(uint32_t port,uint32_t flags,INPUT_STATE* out) {
    assert(port<4 && flags==0); ++state_calls; got_port=port;
    *out={0,{INPUT_GAMEPAD_A,85,86,-123,456,789,-1000}};
    return connected[port]?ERROR_SUCCESS:1;
}
extern "C" uint32_t XamInputSetState(uint32_t port,uint32_t flags,const INPUT_VIBRATION* v) {
    assert(port<4 && flags==0); ++rumble_calls; got_port=port; last_rumble[port]=*v;
    return connected[port]?ERROR_SUCCESS:1;
}
extern "C" NTSTATUS xsdk_audio_speakers(XsdkAudioSpeakers* out) {
    *out=speaker_cfg; return speaker_status;
}

extern "C" NTSTATUS xsdk_thread_set_priority(HANDLE thread,int32_t priority,int32_t* previous) {
    assert(thread==XSDK_CURRENT_THREAD && priority==1 && !previous);
    ++priorities; return 0;
}

int main() {
    sys::SoundThread(); assert(priorities==1);
    assert(!pads::Read(2).connected && state_calls==0);
    assert(!pads::Rumble(2,1,1) && rumble_calls==0);
    pads::End(); assert(rumble_calls==0);
    pads::Load(); pads::Start(); pads::Load(); pads::Start();
    assert(starts==1 && main_ready==1);
    assert(!pads::Read(-1).connected && !pads::Connected(4) && state_calls==0);
    assert(!pads::Connected(0) && got_port==0);
    auto s=pads::Read(2);
    assert(s.connected && got_port==2 && s.lt==85 && s.rt==86 &&
        s.buttons==(1<<pads::A|1<<pads::RT) && s.lx==-123 && s.ly==456 &&
        s.rx==789 && s.ry==-1000);
    assert(pads::Rumble(2,65535,42) && got_port==2 &&
        last_rumble[2].left_motor_speed==65535 && last_rumble[2].right_motor_speed==42);
    connected[2]=false; assert(!pads::Connected(2) && !pads::Read(2).buttons && !pads::Rumble(2,1,1));
    connected[1]=true; assert(pads::Connected(1) && !pads::Connected(2));
    assert(!pads::Rumble(-1,1,1) && !pads::Rumble(4,1,1));
    assert(pads::PlayStation(1)==0 && HostTouchShown()==0 && HostKeyboard()==0.0f);
    pads::End(); assert(rumble_calls==6);
    for(const auto& v:last_rumble) assert(v.left_motor_speed==0 && v.right_motor_speed==0);
    assert(!pads::Connected(1));
    pads::Start(); assert(pads::Connected(1) && starts==1 && main_ready==1);
    pads::End();

    sys::SoundDevice device{};
    assert(sys::AskSoundDevice(device) && device.channels==2 && device.speakers==3 && !device.headphones);
    speaker_cfg=XSDK_AUDIO_SPEAKERS_SURROUND;
    assert(sys::AskSoundDevice(device) && device.channels==6 && device.speakers==0x3f && !device.headphones);
    // Fallback prudente: il formato fisso del driver SDL non deve simulare 5.1.
    speaker_status=-1; assert(sys::AskSoundDevice(device) && device.channels==2 && device.speakers==3);
    std::puts("PASS: pads lifecycle, porte native, hotplug, stop rumble, stereo/5.1 e fallback");
}
