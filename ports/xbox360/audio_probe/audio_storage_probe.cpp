// Prova storage audio reale con soli header numerici sintetici.
// Directory separata: mai usa, sovrascrive o apre i dati Media dell'utente.
#include <windows.h>
#include "../../../host/video.h"
#include "../../../host/audio_wav.h"
#include "../../../src/JSRF/Sound/WaveBank.hpp"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" bool xsdk_log_set_dbgprint(bool);
extern "C" void xsdk_log_write(const char*,...);
extern "C" int HostStreamFrames(const char*);
extern "C" void* HostDiscFileWhole(const char*,unsigned*);
extern "C" void HostDiscFileFree(void*);
extern "C" int HostSoundSetting(int);
extern "C" void HostSoundSettingSet(int,int);
int HostSoundOutputs();
const char* HostSoundOutputWord(int);
int HostSoundOutputOf(const char*);
HostOptions g_options{};

void HostLog(const char* fmt,...) {
    char text[512];va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    xsdk_log_write("%s",text);
}
[[noreturn]] void HostFatal(const char* fmt,...) {
    char text[512];va_list ap;va_start(ap,fmt);vsnprintf(text,sizeof text,fmt,ap);va_end(ap);
    xsdk_log_write("JET2_AUDIO_STORAGE_PROBE_FAIL fatal=%s",text);
    std::abort();
}
extern "C" void HostMissionBuiltFreed(void*) { HostFatal("unexpected mission object in audio storage probe"); }

namespace {
constexpr wchar_t root[]=L"game:/jet2_audio_storage_probe";
constexpr wchar_t media[]=L"game:/jet2_audio_storage_probe/Media";
constexpr wchar_t adx[]=L"game:/jet2_audio_storage_probe/Media/header.adx";
constexpr wchar_t wav[]=L"game:/jet2_audio_storage_probe/Media/header.wav";
constexpr wchar_t shortadx[]=L"game:/jet2_audio_storage_probe/Media/truncated.adx";

bool write_new(const wchar_t* name,const void* bytes,DWORD size,bool& created) {
    HANDLE h=CreateFileW(name,GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    created=true;
    DWORD done=0;
    const bool ok=WriteFile(h,bytes,size,&done,nullptr) && done==size;
    return CloseHandle(h) && ok;
}
int run() {
    // O_EXCL sul root: non si cancellano directory preesistenti.
    if(!CreateDirectoryW(root,nullptr))return 1;
    if(!CreateDirectoryW(media,nullptr)) {RemoveDirectoryW(root);return 2;}
    bool made_adx=false,made_wav=false,made_short=false;
    const auto cleanup=[&](int result) {
        bool ok=true;
        if(made_adx)ok=DeleteFileW(adx)&&ok;
        if(made_wav)ok=DeleteFileW(wav)&&ok;
        if(made_short)ok=DeleteFileW(shortadx)&&ok;
        ok=RemoveDirectoryW(media)&&ok;
        ok=RemoveDirectoryW(root)&&ok;
        return result?result:ok?0:99;
    };
    if(!SetEnvironmentVariableA("JSRF_DATA","game:/jet2_audio_storage_probe") ||
       !SetEnvironmentVariableA("JSRF_SAVE","game:/jet2_audio_storage_probe/save"))
        return cleanup(3);

    // Header ADX fittizio, non contiene frame ADPCM: 48000 Hz, 96000 campioni.
    const uint8_t header[]={0x80,0,0,0x20,3,18,4,2,0,0,0xbb,0x80,0,1,0x77,0};
    if(!write_new(adx,header,sizeof header,made_adx) ||
       !write_new(shortadx,header,12,made_short))return cleanup(4);
    if(HostStreamFrames("D:\\Media\\header.adx")!=121 ||
       HostStreamFrames("A:/Media/header.adx")!=121 ||
       HostStreamFrames("D:\\Media\\truncated.adx")!=0 ||
       HostStreamFrames("D:\\Media\\missing.adx")!=0)return cleanup(5);
    unsigned size=0;
    void* bytes=HostDiscFileWhole("D:\\Media\\header.adx",&size);
    const bool same=bytes && size==sizeof header && !std::memcmp(bytes,header,sizeof header);
    if(bytes)HostDiscFileFree(bytes);
    if(!same)return cleanup(6);

    // RIFF di diagnostica IEEE float, 6 canali, un frame di zeri numerici.
    uint8_t wave[soundbytes::wav_header_bytes+6*sizeof(float)]{};
    const float samples[6]{};
    if(!soundbytes::wav_header(wave,sizeof wave,1,6) ||
       !soundbytes::wav_samples(wave+soundbytes::wav_header_bytes,6*sizeof(float),samples,6) ||
       !write_new(wav,wave,sizeof wave,made_wav))return cleanup(7);
    bytes=HostDiscFileWhole("D:\\Media\\header.wav",&size);
    jet2::xbox360::bank::WaveEntry e{};
    const bool decoded=bytes && size==sizeof wave &&
        jet2::xbox360::bank::riff(bytes,size,e) && e.tag==3 && e.channels==6 &&
        e.rate==48000 && e.bits==32 && !std::memcmp(bytes,wave,sizeof wave);
    if(bytes)HostDiscFileFree(bytes);
    if(!decoded)return cleanup(8);

    // Settings veri del target; nessun launcher/INI desktop, nessun accesso al save utente.
    if(HostSoundSetting(0)!=-1 || HostSoundSetting(1)!=-1 || HostSoundSetting(2)!=-1)return cleanup(9);
    HostSoundSettingSet(0,120);HostSoundSettingSet(1,-5);HostSoundSettingSet(2,7);
    if(HostSoundSetting(0)!=100 || HostSoundSetting(1)!=0 || HostSoundSetting(2)!=2 ||
       HostSoundOutputs()!=4 || HostSoundOutputOf("7.1")!=3 ||
       std::strcmp(HostSoundOutputWord(3),"5.1"))return cleanup(10);
    return cleanup(0);
}
}
int main() {
    xsdk_log_set_dbgprint(true);
    xsdk_log_write("JET2_AUDIO_STORAGE_PROBE_BEGIN");
    const int result=run();
    xsdk_log_write("JET2_AUDIO_STORAGE_PROBE_%s code=%d",result?"FAIL":"PASS",result);
    return result;
}
