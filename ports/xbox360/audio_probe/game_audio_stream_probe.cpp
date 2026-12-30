// Vero stream ADX: filesystem -> CRI -> DirectSound -> mixer -> SDL.
// Nessun file del gioco, nessuna musica.
#include "MUSASHI/ISoundSystem.hpp"
#include "adx_stream_fixture.hpp"
#include <new>
// ABI del servizio host/posix/kernel.cpp; non si include windows.h host
// insieme all'XTL del gioco (tipi diversi con layout PPC32 equivalente).
struct _SECURITY_ATTRIBUTES;
extern "C" BOOL CreateDirectoryW(const wchar_t*,_SECURITY_ATTRIBUTES*);
extern "C" BOOL RemoveDirectoryW(const wchar_t*);
extern "C" BOOL DeleteFileW(const wchar_t*);
extern "C" BOOL SetEnvironmentVariableA(const char*,const char*);
extern "C" HANDLE CreateFileW(const wchar_t*,DWORD,DWORD,_SECURITY_ATTRIBUTES*,DWORD,DWORD,HANDLE);
constexpr DWORD kCreateNew=1;
extern "C" bool xsdk_log_set_dbgprint(bool);
extern "C" void xsdk_log_write(const char*,...);
extern ISoundSystem *g_soundSystem;
extern HRESULT __stdcall CreateSoundSystem(DWORD,IUnknown**,IUnknown*);
extern HRESULT StartADX();
extern int ShutdownAdx();
extern "C" int HostAdxReady();
extern "C" bool HostShutdownAudio();
extern "C" void HostAudioStreamProbeEnable();
extern "C" void HostAudioStreamProbeSnapshot(unsigned*,unsigned*);
struct ADX_TALK;
extern "C" ADX_TALK *ADXT_Create(int,void*,int);
extern "C" void ADXT_Destroy(ADX_TALK*);
extern "C" void ADXT_Stop(ADX_TALK*);
extern "C" int ADXT_GetStat(ADX_TALK*);
extern "C" int ADXT_GetErrCode(ADX_TALK*);
extern "C" int ADXT_GetNumSmplObuf(ADX_TALK*,int);
extern "C" void ADXT_SetWaitPlayStart(ADX_TALK*,int);
extern "C" void ADXT_GetTimeSfreq(ADX_TALK*,int*,int*);
extern "C" void ADXT_StartFname(ADX_TALK*,char*);
extern "C" void ADXCRS_Lock();
extern "C" void ADXCRS_Unlock();

constexpr int work_bytes(int channels,int streams) {
    return ((25000*channels*44/44*(streams+1)+2048)/2048*2048+36)+
           0x2060*channels*2+64;
}
static constexpr auto fixture=adx_fixture::bytes();
static int run() {
    const wchar_t root[]=L"game:/jet2_adx_stream_probe";
    const wchar_t file[]=L"game:/jet2_adx_stream_probe/diagnostic.adx";
    if(!CreateDirectoryW(root,nullptr))return 1;
    bool created=false, initialized=false;
    IUnknown *unknown=nullptr;
    ADX_TALK *handle=nullptr;
    unsigned char *work=nullptr;
    auto end=[&](int rc) {
        if(handle){ADXT_Stop(handle);ADXT_Destroy(handle);handle=nullptr;}
        delete[] work;
        if(initialized && (ShutdownAdx()!=0 || HostAdxReady()) && !rc)rc=90;
        if(unknown){ if(unknown->Release()!=0 && !rc)rc=91; g_soundSystem=nullptr; }
        if(created && !DeleteFileW(file) && !rc)rc=92;
        if(!RemoveDirectoryW(root) && !rc)rc=93;
        return rc;
    };
    if(!SetEnvironmentVariableA("JSRF_DATA","game:/jet2_adx_stream_probe") ||
       !SetEnvironmentVariableA("JSRF_MUTE","0"))return end(2);
    HANDLE f=CreateFileW(file,GENERIC_WRITE,0,nullptr,kCreateNew,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return end(3);
    created=true;
    DWORD wrote=0;
    bool ok=WriteFile(f,fixture.data(),fixture.size(),&wrote,nullptr)&&wrote==fixture.size();
    ok=CloseHandle(f)&&ok;
    if(!ok)return end(4);
    HostAudioStreamProbeEnable();
    if(CreateSoundSystem(0,&unknown,nullptr)<0 || !unknown)return end(5);
    g_soundSystem=reinterpret_cast<ISoundSystem*>(unknown);
    initialized=true;
    if(StartADX()<0 || !HostAdxReady())return end(6);
    constexpr int n=work_bytes(2,16);
    work=new(std::nothrow) unsigned char[n];
    if(!work || !(handle=ADXT_Create(2,work,n)))return end(7);
    // Stesso entry point usato da CTrtADXStreamManagerXbox. Due cicli
    // per verificare riuso effettivo di file, SJ, ring buffer e handle.
    char path[]="D:\\diagnostic.adx";
    for(int cycle=0;cycle<2;++cycle) {
        unsigned beforeBlocks=0,beforeNonzero=0;
        HostAudioStreamProbeSnapshot(&beforeBlocks,&beforeNonzero);
        // La title/ending demo del gioco aspetta GetMusicState()==2:
        // il suo manager rilascia WaitPlayStart solo a 0x2000 campioni.
        // Riproduciamo espressamente la stessa soglia nel primo ciclo.
        ADXT_SetWaitPlayStart(handle,cycle==0?1:0);
        ADXT_StartFname(handle,path);
        if(cycle==0) {
            bool ready=false;
            int stat=0,error=0,buffered=0;
            for(int i=0;i<200;++i) {
                ADXCRS_Lock();
                stat=ADXT_GetStat(handle); error=ADXT_GetErrCode(handle);
                buffered=ADXT_GetNumSmplObuf(handle,0);
                if(!error && stat==2 && buffered>=0x2000) {
                    ADXT_SetWaitPlayStart(handle,0);ready=true;
                }
                ADXCRS_Unlock();
                if(ready || error || stat>=3)break;
                Sleep(25);
            }
            xsdk_log_write("JET2_ADX_STREAM_PREBUFFER ready=%d stat=%d error=%d buffered=%d",ready,stat,error,buffered);
            if(!ready)return end(11);
        }
        bool active=false, progressing=false, ended=false;
        int state=0,error=0,count=0,rate=0,previous=0;
        for(int i=0;i<600;++i) {
            ADXCRS_Lock();
            state=ADXT_GetStat(handle); error=ADXT_GetErrCode(handle);
            ADXT_GetTimeSfreq(handle,&count,&rate);
            ADXCRS_Unlock();
            if(error)break;
            if(state==3 || state==4){
                active=true;
                if(count>previous && count>0 && count<(int)adx_fixture::samples &&
                   rate==(int)adx_fixture::rate)progressing=true;
                previous=count;
            }
            if(state==5){ended=true;break;}
            Sleep(25);
        }
        unsigned blocks=0,nonzero=0;
        HostAudioStreamProbeSnapshot(&blocks,&nonzero);
        xsdk_log_write("JET2_ADX_STREAM cycle=%d stat=%d error=%d samples=%d rate=%d active=%d advancing=%d queued=%u nonzero=%u",
                       cycle,state,error,count,rate,active,progressing,blocks-beforeBlocks,nonzero-beforeNonzero);
        if(error || !active || !progressing || !ended || count!=(int)adx_fixture::samples ||
           rate!=(int)adx_fixture::rate || blocks==beforeBlocks || nonzero==beforeNonzero)return end(8+cycle);
        ADXT_Stop(handle);
        if(ADXT_GetStat(handle)!=0)return end(10);
    }
    return end(0);
}
int main() {
    xsdk_log_set_dbgprint(true);
    int rc=run();
    const bool joined=HostShutdownAudio();
    const bool again=joined && HostShutdownAudio();
    if(!rc && (!joined || !again))rc=94;
    xsdk_log_write("JET2_ADX_STREAM_MIXER_JOIN joined=%d again=%d",int(joined),int(again));
    xsdk_log_write("JET2_ADX_STREAM_%s rc=%d",rc?"FAIL":"PASS",rc);
    return rc;
}
