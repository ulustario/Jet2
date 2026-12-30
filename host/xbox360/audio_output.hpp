// Uscita SDL-xenon: il mixer produce float nativi a 48 kHz.
// L'unico client xsdk_audio rimane quello del driver SDL.
#pragma once
#include <SDL3/SDL.h>
#include <cstring>

namespace xbox360audio {
constexpr int rate=48000;
constexpr int device_channels=6;
constexpr int device_frames=256;

inline bool initialize() {
    // Impedisce un falso successo con backend dummy o diverso da xsdk.
    if (!SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER,"xsdk",SDL_HINT_OVERRIDE))
        return false;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    const char* driver=SDL_GetCurrentAudioDriver();
    if (driver && std::strcmp(driver,"xsdk")==0) return true;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return false;
}

// 7.1 non e disponibile: il chiamante configura il mixer in 5.1.
inline int channels(int requested) {
    return requested<=2 ? 2 : device_channels;
}

inline SDL_AudioStream* open(int requested) {
    // SDL_AUDIO_F32 e l'ordine nativo del processore, BE su PowerPC.
    const SDL_AudioSpec source={SDL_AUDIO_F32,channels(requested),rate};
    auto* stream=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&source,nullptr,nullptr);
    if (!stream) return nullptr;

    const SDL_AudioDeviceID device=SDL_GetAudioStreamDevice(stream);
    SDL_AudioSpec spec{};
    int frames=0;
    // Non accettare un dispositivo che richieda ricampionamento o non esponga
    // il formato documentato. Stereo viene esteso a sei canali da SDL.
    if (!device || !SDL_GetAudioDeviceFormat(device,&spec,&frames) ||
        spec.freq!=rate || spec.format!=SDL_AUDIO_F32BE ||
        spec.channels!=device_channels || frames!=device_frames ||
        !SDL_ResumeAudioStreamDevice(stream)) {
        SDL_DestroyAudioStream(stream);
        return nullptr;
    }
    return stream;
}

inline void close(SDL_AudioStream*& stream) {
    if (stream) SDL_DestroyAudioStream(stream);
    stream=nullptr;
}
} // namespace xbox360audio
