// Prova reale dello stream Jet2 a 48 kHz. Solo zero e impulsi numerici.
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "../../../host/xbox360/audio_output.hpp"
#include <xsdk/audio.h>
#include <xsdk/log.h>
#include <cstdio>

namespace {
constexpr int frame_count=480;
constexpr int block_count=6;
constexpr int wait_ms=3000;
int failed=0;

bool check(const char* label,bool pass) {
    xsdk_log_write("JET2_AUDIO_%s %s",pass?"PASS":"FAIL",label);
    if (!pass) {
        ++failed;
        xsdk_log_write("SDL error: %s",SDL_GetError());
    }
    return pass;
}

void run(int channels) {
    xsdk_log_write("JET2_AUDIO_BEGIN channels=%d",channels);
    auto* stream=xbox360audio::open(channels);
    if (!check("open-xsdk-stream",stream!=nullptr)) return;
    SDL_AudioSpec source{},destination{};
    const bool format=SDL_GetAudioStreamFormat(stream,&source,&destination);
    check("48k-native-source-and-48k-device",format &&
          source.freq==48000 && source.format==SDL_AUDIO_F32 &&
          source.channels==channels && destination.freq==48000 &&
          destination.format==SDL_AUDIO_F32BE && destination.channels==6);

    // Fermiamo il consumo prima di verificare i byte in attesa, come
    // nell'API che il mixer Jet2 usa per misurare la profondita della coda.
    bool ready=check("pause",SDL_PauseAudioStreamDevice(stream));
    float samples[frame_count*6]{};
    const int block_bytes=frame_count*channels*int(sizeof(float));
    if (ready) {
        bool queued=true;
        for(int block=0;block<block_count;++block) {
            // Un solo campione a bassissima ampiezza: nessuna musica.
            samples[0]=block==0?0.03125f:0.0f;
            queued=SDL_PutAudioStreamData(stream,samples,block_bytes) && queued;
        }
        check("put-six-blocks",queued);
        const int before=SDL_GetAudioStreamQueued(stream);
        xsdk_log_write("JET2_AUDIO_QUEUE before=%d expected=%d",before,block_bytes*block_count);
        check("queue-bytes",before==block_bytes*block_count);
        check("flush",SDL_FlushAudioStream(stream));
        ready=check("resume",SDL_ResumeAudioStreamDevice(stream));
        if (ready) {
            int after=SDL_GetAudioStreamQueued(stream);
            const Uint64 until=SDL_GetTicks()+wait_ms;
            while (after>0 && SDL_GetTicks()<until) {
                SDL_Delay(10);
                after=SDL_GetAudioStreamQueued(stream);
            }
            xsdk_log_write("JET2_AUDIO_QUEUE after=%d",after);
            check("queue-consumed-within-3s",after==0);
        }
    }

    XsdkAudioStats stats{};
    xsdk_audio_stats(&stats);
    xsdk_log_write("JET2_AUDIO_STATS played=%u silent=%u fewest=%u max-wait-us=%u",
        unsigned(stats.played),unsigned(stats.silent),unsigned(stats.fewest_queued),unsigned(stats.longest_wait_us));
    // Le statistiche sono solo diagnostiche: il test non verifica l'audio fisico.
    xbox360audio::close(stream);
    check("stream-closed",stream==nullptr);
}
}

int main() {
    xsdk_log_set_dbgprint(true);
    xsdk_log_write("JET2_AUDIO_PROBE_BEGIN");
    SDL_SetMainReady();
    if (check("init-real-xsdk-driver",xbox360audio::initialize())) {
        static_assert(SDL_AUDIO_F32==SDL_AUDIO_F32BE,"Il target deve produrre float BE nativi");
        run(2);
        // Il secondo stream verifica anche che sia stato rilasciato il client
        // unico XSDK quando abbiamo chiuso il primo stream.
        run(6);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    xsdk_log_write("JET2_AUDIO_PROBE_%s failures=%d",failed?"FAIL":"PASS",failed);
    return failed?1:0;
}
