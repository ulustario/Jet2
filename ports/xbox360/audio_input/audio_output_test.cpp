// Mock delle API SDL reali; nessun dispositivo o contenuto audio.
#include "../../../host/xbox360/audio_output.hpp"
#include <cassert>

static int hints=0, inits=0, quits=0, opens=0, closes=0, resumes=0;
static bool hint_ok=true, init_ok=true, open_ok=true, spec_ok=true, resume_ok=true;
static const char* driver="xsdk";
static SDL_AudioSpec device_spec={SDL_AUDIO_F32BE,6,48000}, input{};
static int frames=256;
static SDL_AudioStream* fake=reinterpret_cast<SDL_AudioStream*>(0x1000);

extern "C" bool SDLCALL SDL_SetHintWithPriority(const char* name,const char* value,SDL_HintPriority priority) {
    ++hints;
    assert(std::strcmp(name,SDL_HINT_AUDIO_DRIVER)==0 && std::strcmp(value,"xsdk")==0 && priority==SDL_HINT_OVERRIDE);
    return hint_ok;
}
extern "C" bool SDLCALL SDL_InitSubSystem(SDL_InitFlags flags) { ++inits; assert(flags==SDL_INIT_AUDIO); return init_ok; }
extern "C" void SDLCALL SDL_QuitSubSystem(SDL_InitFlags flags) { ++quits; assert(flags==SDL_INIT_AUDIO); }
extern "C" const char* SDLCALL SDL_GetCurrentAudioDriver() { return driver; }
extern "C" SDL_AudioStream* SDLCALL SDL_OpenAudioDeviceStream(SDL_AudioDeviceID device,const SDL_AudioSpec* spec,SDL_AudioStreamCallback callback,void* context) {
    assert(device==SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK && !callback && !context);
    ++opens; input=*spec; return open_ok ? fake : nullptr;
}
extern "C" SDL_AudioDeviceID SDLCALL SDL_GetAudioStreamDevice(SDL_AudioStream* stream) { assert(stream==fake); return 42; }
extern "C" bool SDLCALL SDL_GetAudioDeviceFormat(SDL_AudioDeviceID device,SDL_AudioSpec* spec,int* samples) {
    assert(device==42); *spec=device_spec; *samples=frames; return spec_ok;
}
extern "C" bool SDLCALL SDL_ResumeAudioStreamDevice(SDL_AudioStream* stream) { assert(stream==fake); ++resumes; return resume_ok; }
extern "C" void SDLCALL SDL_DestroyAudioStream(SDL_AudioStream* stream) { assert(stream==fake); ++closes; }

int main() {
    using namespace xbox360audio;
    assert(initialize() && hints==1 && inits==1 && quits==0);
    driver="dummy"; assert(!initialize() && quits==1);
    driver="xsdk"; hint_ok=false; assert(!initialize() && inits==2);
    hint_ok=true; init_ok=false; assert(!initialize() && quits==1);
    static_assert(rate==48000);
    auto* stream=open(2);
    assert(stream==fake && input.freq==48000 && input.channels==2 && input.format==SDL_AUDIO_F32);
    close(stream); assert(!stream && closes==1); close(stream); assert(closes==1);
    stream=open(6); assert(stream==fake && input.channels==6);
    close(stream);
    stream=open(8); assert(stream==fake && input.channels==6);
    close(stream);
    const int good_resumes=resumes;
    device_spec.freq=44100; assert(!open(2) && closes==4 && resumes==good_resumes);
    device_spec.freq=48000; device_spec.format=SDL_AUDIO_F32LE; assert(!open(2) && closes==5);
    device_spec.format=SDL_AUDIO_F32BE; frames=512; assert(!open(2) && closes==6);
    frames=256; spec_ok=false; assert(!open(2) && closes==7);
    spec_ok=true; resume_ok=false; assert(!open(2) && closes==8);
    open_ok=false; assert(!open(2) && closes==8);
    return 0;
}
