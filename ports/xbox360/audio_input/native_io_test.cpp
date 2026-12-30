#include "native_io.hpp"
#include <cassert>
#include <cstdio>
using namespace jet2::xbox360::io;

constexpr INPUT_GAMEPAD blank{};
constexpr INPUT_GAMEPAD edge{uint16_t(INPUT_GAMEPAD_A|INPUT_GAMEPAD_RIGHT_SHOULDER|INPUT_GAMEPAD_DPAD_UP|INPUT_GAMEPAD_GUIDE),
    85, 86, -32768, 32767, 123, -456};
constexpr auto s=to_pad(edge);
static_assert(s.connected && s.buttons==(1<<pads::A|1<<pads::RB|1<<pads::UP|1<<pads::RT));
static_assert(s.lt==85 && s.rt==86 && s.lx==-32768 && s.ly==32767 && s.rx==123 && s.ry==-456);
static_assert(to_pad(blank).buttons==0 && to_pad(blank).ly==0);
constexpr INPUT_GAMEPAD all{0xffff,255,255,0,0,0,0};
static_assert(to_pad(all).buttons==0xffff);
static_assert(!valid_port(-1) && valid_port(0) && valid_port(3) && !valid_port(4));
constexpr bool layout_ok() {
    SpeakerLayout out{};
    if (!speaker_layout(XSDK_AUDIO_SPEAKERS_STEREO,out) || out.channels!=2 || out.speakers!=3 || out.headphones) return false;
    return speaker_layout(XSDK_AUDIO_SPEAKERS_SURROUND,out) && out.channels==6 && out.speakers==0x3f && !out.headphones;
}
static_assert(layout_ok());

static uint32_t status=0;
static uint32_t pad_calls=0, rumble_calls=0, got_port=99;
static INPUT_VIBRATION got_rumble{};
static XsdkAudioSpeakers speakers=XSDK_AUDIO_SPEAKERS_STEREO;
static NTSTATUS speaker_status=0;
extern "C" uint32_t XamInputGetState(uint32_t port,uint32_t flags,INPUT_STATE* out) {
    assert(flags==0); ++pad_calls; got_port=port;
    *out={0,edge}; return status;
}
extern "C" uint32_t XamInputSetState(uint32_t port,uint32_t flags,const INPUT_VIBRATION* v) {
    assert(flags==0); ++rumble_calls; got_port=port; got_rumble=*v; return status;
}
extern "C" NTSTATUS xsdk_audio_speakers(XsdkAudioSpeakers* out) { *out=speakers; return speaker_status; }
int main() {
    assert(!read_pad(-1).connected && !read_pad(4).connected && pad_calls==0);
    assert(read_pad(2).connected && got_port==2 && pad_calls==1);
    status=1; assert(!read_pad(2).connected && !read_pad(2).buttons);
    assert(!rumble(4,1,1) && rumble_calls==0);
    status=0; assert(rumble(3,65535,0) && got_port==3 &&
        got_rumble.left_motor_speed==65535 && got_rumble.right_motor_speed==0);
    SpeakerLayout out{};
    assert(query_speakers(out) && out.channels==2);
    speakers=XSDK_AUDIO_SPEAKERS_SURROUND; assert(query_speakers(out) && out.channels==6);
    speaker_status=-1; assert(!query_speakers(out) && out.channels==0);
    std::puts("PASS: native pad ports, buttons, axes, triggers, rumble, stereo/5.1, disconnect/failure");
}
