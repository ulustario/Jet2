// Adapter nativo per le future unità host/pads e sys del target Xbox 360.
// Non apre un secondo dispositivo audio: SDL-xenon possiede già il client XSDK.
#pragma once
#include "../../../host/pad_state.h"
#include <xsdk/kernel.h>
#include <xsdk/audio.h>

namespace jet2::xbox360::io {

constexpr bool valid_port(int port) { return port >= 0 && port < 4; }

// Punti cardinali, trigger e pulsanti del pad 360 sono già in unità native.
// Non invertire gli assi Y (XInput è positivo verso l'alto); le soglie
// coincidono con host/pads.cpp, che usa >85 per i trigger.
constexpr pads::State to_pad(const INPUT_GAMEPAD& p) {
    constexpr struct { uint16_t native; pads::Button target; } map[] = {
        {INPUT_GAMEPAD_A,pads::A}, {INPUT_GAMEPAD_B,pads::B},
        {INPUT_GAMEPAD_X,pads::X}, {INPUT_GAMEPAD_Y,pads::Y},
        {INPUT_GAMEPAD_LEFT_SHOULDER,pads::LB}, {INPUT_GAMEPAD_RIGHT_SHOULDER,pads::RB},
        {INPUT_GAMEPAD_BACK,pads::BACK}, {INPUT_GAMEPAD_START,pads::START},
        {INPUT_GAMEPAD_LEFT_THUMB,pads::L3}, {INPUT_GAMEPAD_RIGHT_THUMB,pads::R3},
        {INPUT_GAMEPAD_DPAD_UP,pads::UP}, {INPUT_GAMEPAD_DPAD_DOWN,pads::DOWN},
        {INPUT_GAMEPAD_DPAD_LEFT,pads::LEFT}, {INPUT_GAMEPAD_DPAD_RIGHT,pads::RIGHT}
    };
    pads::State s{};
    s.connected=true;
    for (const auto& m : map) if (p.buttons & m.native) s.buttons |= uint16_t(1 << m.target);
    s.lt=p.left_trigger; s.rt=p.right_trigger;
    if (s.lt>85) s.buttons |= uint16_t(1 << pads::LT);
    if (s.rt>85) s.buttons |= uint16_t(1 << pads::RT);
    s.lx=p.thumb_lx; s.ly=p.thumb_ly;
    s.rx=p.thumb_rx; s.ry=p.thumb_ry;
    return s;
}

// Le porte 0..3 mantengono l'indice nativo XAM; un pad assente non viene
// spostato automaticamente su una porta diversa. Nessun input precedente.
inline pads::State read_pad(int port) {
    INPUT_STATE state{};
    if (!valid_port(port) || XamInputGetState(uint32_t(port),0,&state)!=ERROR_SUCCESS) return {};
    return to_pad(state.gamepad);
}
inline bool rumble(int port, uint16_t left, uint16_t right) {
    if (!valid_port(port)) return false;
    const INPUT_VIBRATION v{left,right};
    return XamInputSetState(uint32_t(port),0,&v)==ERROR_SUCCESS;
}

struct SpeakerLayout { int channels; unsigned speakers; bool headphones; };
// Windows WAVEFORMATEXTENSIBLE mask: FL/FR = 3; 5.1 FL/FR/FC/LFE/BL/BR = 0x3F.
// SDL descrive sempre il formato del driver (6 canali), non la dashboard.
constexpr bool speaker_layout(XsdkAudioSpeakers cfg, SpeakerLayout& out) {
    if (cfg==XSDK_AUDIO_SPEAKERS_STEREO) { out={2,0x3,false}; return true; }
    if (cfg==XSDK_AUDIO_SPEAKERS_SURROUND) { out={6,0x3F,false}; return true; }
    out={}; return false;
}
inline bool query_speakers(SpeakerLayout& out) {
    XsdkAudioSpeakers cfg{};
    if (!NT_SUCCESS(xsdk_audio_speakers(&cfg))) { out={}; return false; }
    return speaker_layout(cfg,out);
}

} // namespace jet2::xbox360::io
