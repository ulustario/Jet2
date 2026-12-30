// Vero mixer nativo + SDL: silenzio sintetico, nessun asset.
#include <windows.h>
#include "../../../host/video.h"
#include "../../../host/posix/sys.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cmath>

extern "C" bool xsdk_log_set_dbgprint(bool);
extern "C" void xsdk_log_write(const char*,...);
extern "C" HRESULT __stdcall DirectSoundCreate(const void*,void**,void*);
extern "C" ULONG __stdcall IDirectSound_Release(void*);
extern "C" bool HostShutdownAudio();
extern "C" void HostAudioStreamProbeEnable();
extern "C" void HostAudioStreamProbeSnapshot(unsigned*,unsigned*);
HostOptions g_options{};

void HostLog(const char* fmt,...) {
    char text[512];
    va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    xsdk_log_write("%s",text);
}
[[noreturn]] void HostFatal(const char* fmt,...) {
    char text[512];
    va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    xsdk_log_write("JET2_MIXER_SHUTDOWN_PROBE_FAIL fatal=%s",text);
    std::abort();
}
// Il registry WideOwnership e quello del CPU port. Questo hook non
// dovrebbe essere chiamato: il probe non alloca missioni o file del gioco.
extern "C" void HostMissionBuiltFreed(void*) {
    HostFatal("unexpected mission allocation in mixer-only probe");
}

int main() {
    xsdk_log_set_dbgprint(true);
    xsdk_log_write("JET2_MIXER_SHUTDOWN_PROBE_BEGIN");
    // Dispositivo reale SDL-xenon, nessun modo mute/dump.
    if(!SetEnvironmentVariableA("JSRF_MUTE","0") ||
       !SetEnvironmentVariableA("JSRF_SOUNDDUMP",nullptr))return 1;
    g_options.speakers=2;
    HostAudioStreamProbeEnable();
    void *sound=nullptr;
    if(DirectSoundCreate(nullptr,&sound,nullptr)!=S_OK || !sound)return 2;
    unsigned blocks=0,nonzero=0;
    for(int i=0;i<200;++i) {
        HostAudioStreamProbeSnapshot(&blocks,&nonzero);
        if(blocks>=6)break;
        Sleep(25);
    }
    IDirectSound_Release(sound);
    const bool joined=HostShutdownAudio();
    const bool again=joined && HostShutdownAudio(); // idempotenza
    sound=nullptr;
    const bool final=DirectSoundCreate(nullptr,&sound,nullptr)<0 && !sound;
    unsigned stopped=0,lastNonzero=0;
    HostAudioStreamProbeSnapshot(&stopped,&lastNonzero);
    Sleep(100);
    unsigned after=0,afterNonzero=0;
    HostAudioStreamProbeSnapshot(&after,&afterNonzero);
    const bool ok=blocks>=6 && nonzero==0 && lastNonzero==0 &&
                  afterNonzero==0 && joined && again && final && stopped==after;
    xsdk_log_write("JET2_MIXER_SHUTDOWN_PROBE_%s queued=%u stopped=%u after=%u joined=%d again=%d final=%d",
        ok?"PASS":"FAIL",blocks,stopped,after,int(joined),int(again),int(final));
    return ok?0:3;
}
