// Link effettivo host/sound.cpp, dsp56300.cpp e spatial.cpp.
// Niente device/thread/asset: simula solo le primitive OS non disponibili.
#include <windows.h>
#include "../../../host/video.h"
#include <cassert>
#include <cmath>

HostOptions g_options{};
extern "C" void InitializeCriticalSection(CRITICAL_SECTION*) {}
extern "C" void EnterCriticalSection(CRITICAL_SECTION*) {}
extern "C" void LeaveCriticalSection(CRITICAL_SECTION*) {}
extern "C" BOOL SwitchToThread() { return 1; }
void HostLog(const char*,...) {}
extern "C" bool HostAudioSyntheticFrame(bool native,bool surround,float* measured);

int main() {
    for(bool surround:{false,true}) {
        for(bool native:{false,true}) {
            float out[6]{};
            assert(HostAudioSyntheticFrame(native,surround,out));
            assert(std::fabs(out[0]-0.0625f)<0.001f);
            assert(std::fabs(out[1]+0.03125f)<0.001f);
            for(int i=2;i<6;++i) assert(std::fabs(out[i])<0.001f);
        }
    }
    return 0;
}
