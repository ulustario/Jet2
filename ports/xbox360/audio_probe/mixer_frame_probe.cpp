// Prova reale Frame del mixer su PowerPC e thread del kernel Jet2.
// I numeri sono PCM sintetici costanti; non si apre il dispositivo audio.
#include <windows.h>
#include "../../../host/video.h"
#include "../../../host/posix/sys.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cmath>

extern "C" bool xsdk_log_set_dbgprint(bool);
extern "C" void xsdk_log_write(const char*,...);
extern "C" bool HostAudioSyntheticFrame(bool native,bool surround,float* measured);
HostOptions g_options{};

void HostLog(const char* fmt,...) {
    char text[512];
    va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    xsdk_log_write("%s",text);
}
[[noreturn]] void HostFatal(const char* fmt,...) {
    char text[512];
    va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    xsdk_log_write("JET2_MIXER_FRAME_PROBE_FAIL fatal=%s",text);
    std::abort();
}
// Il registry WideOwnership e quello del CPU port. Questo hook non
// dovrebbe essere chiamato: il probe non alloca missioni o file del gioco.
extern "C" void HostMissionBuiltFreed(void*) {
    HostFatal("unexpected mission allocation in mixer-only probe");
}

static DWORD worker(void*) {
    sys::SoundThread();
    int failures=0;
    for(int mode=0;mode<2;++mode) {
        for(int order=0;order<2;++order) {
            float out[6]{};
            const bool ran=HostAudioSyntheticFrame(order!=0,mode!=0,out);
            bool pass=ran && std::fabs(out[0]-0.0625f)<0.001f &&
                           std::fabs(out[1]+0.03125f)<0.001f;
            for(int i=2;i<6;++i) pass=pass && std::fabs(out[i])<0.001f;
            xsdk_log_write("JET2_MIXER_FRAME_%s channels=%d order=%s left=%f right=%f",
                pass?"PASS":"FAIL",mode?6:2,order?"native":"little",double(out[0]),double(out[1]));
            failures+=!pass;
        }
    }
    return DWORD(failures);
}
int main() {
    xsdk_log_set_dbgprint(true);
    xsdk_log_write("JET2_MIXER_FRAME_PROBE_BEGIN");
    DWORD id=0;
    HANDLE thread=KernelCreateThread(nullptr,0x20000,worker,nullptr,0,&id);
    if(!thread) {
        xsdk_log_write("JET2_MIXER_FRAME_PROBE_FAIL create-thread");
        return 1;
    }
    const DWORD wait=WaitForSingleObject(thread,15000);
    DWORD code=0xffffffff;
    const bool status=wait==0 && GetExitCodeThread(thread,&code);
    const bool closed=CloseHandle(thread);
    const bool ok=status && code==0 && closed;
    xsdk_log_write("JET2_MIXER_FRAME_PROBE_%s wait=%u worker=%u close=%d",
        ok?"PASS":"FAIL",unsigned(wait),unsigned(code),int(closed));
    return ok?0:1;
}
