// Vero init audio del gioco, senza caricare alcun file o riprodurre musica.
#include "MUSASHI/ISoundSystem.hpp"
#include <new>
#include <cstdint>

extern "C" bool xsdk_log_set_dbgprint(bool);
extern "C" void xsdk_log_write(const char*,...);
extern ISoundSystem *g_soundSystem;
extern HRESULT __stdcall CreateSoundSystem(DWORD,IUnknown**,IUnknown*);
extern HRESULT StartADX();
extern int ShutdownAdx();
extern "C" int HostAdxReady();
extern "C" bool HostShutdownAudio();
extern "C" volatile int adxm_vsync_cnt,adxm_mwidle_cnt;
struct ADX_TALK;
extern "C" ADX_TALK *ADXT_Create(int,void*,int);
extern "C" void ADXT_Destroy(ADX_TALK*);
extern "C" int ADXT_GetStat(ADX_TALK*);
extern "C" int ADXT_GetErrCode(ADX_TALK*);
extern "C" int ADXT_GetNumSmplObuf(ADX_TALK*,int);
extern "C" void ADXT_StartFname(ADX_TALK*,char*);

// Stessa formula CharacterPortraits.hpp (numero stream 4 o 16 a 44100).
constexpr int work_bytes(int channels,int streams) {
    return ((25000*channels*44/44*(streams+1)+2048)/2048*2048+36)+
           0x2060*channels*2+64;
}
int main() {
    xsdk_log_set_dbgprint(true);
    int rc=0;
    for(int cycle=0;cycle<2 && !rc;++cycle) {
        IUnknown *unknown=nullptr;
        if(CreateSoundSystem(0,&unknown,nullptr)<0 || !unknown){ rc=1;break; }
        g_soundSystem=reinterpret_cast<ISoundSystem*>(unknown);
        ADX_TALK *handles[4]{};
        unsigned char *work[4]{};
        int beforeV=__atomic_load_n(&adxm_vsync_cnt,__ATOMIC_ACQUIRE);
        int beforeI=__atomic_load_n(&adxm_mwidle_cnt,__ATOMIC_ACQUIRE);
        if(StartADX()<0 || !HostAdxReady())rc=2;
        if(!rc && (StartADX()<0 || !HostAdxReady()))rc=3;
        for(int i=0;i<4 && !rc;++i) {
            int n=work_bytes(2,i?4:16);
            work[i]=new(std::nothrow) unsigned char[n];
            if(!work[i]){rc=4;break;}
            handles[i]=ADXT_Create(2,work[i],n);
            if(!handles[i]){rc=5;break;}
            if(ADXT_GetStat(handles[i])!=0 || ADXT_GetErrCode(handles[i])!=0 ||
               ADXT_GetNumSmplObuf(handles[i],0)!=0){rc=6;break;}
        }
        // Come il manager originale: quattro handle, uno grande e tre
        // piccoli. Il pool deve riutilizzare uno slot liberato mentre i
        // server nativi sono attivi, senza lasciare lock o risorse pendenti.
        if(!rc) {
            ADXT_Destroy(handles[2]); handles[2]=nullptr;
            if(auto *invalid=ADXT_Create(2,work[2],16)){ // area volutamente insufficiente
                ADXT_Destroy(invalid); rc=12;
            }
            if(!rc) {
                handles[2]=ADXT_Create(2,work[2],work_bytes(2,4));
                if(!handles[2] || ADXT_GetStat(handles[2])!=0)rc=13;
            }
        }
        // Entrambi i tipi di worker devono aver girato realmente.
        bool heartbeat=false;
        for(int i=0;i<40 && !rc;++i) {
            if(__atomic_load_n(&adxm_vsync_cnt,__ATOMIC_ACQUIRE)!=beforeV &&
               __atomic_load_n(&adxm_mwidle_cnt,__ATOMIC_ACQUIRE)!=beforeI) {
                heartbeat=true;break;
            }
            Sleep(25);
        }
        if(!rc&&!heartbeat)rc=7;
        // Esercita errore vero di apertura con nome vuoto (nessun file).
        // Il ramo non deve effettuare un secondo unlock o rompere i worker.
        if(!rc) {
            char empty[]="";
            ADXT_StartFname(handles[0],empty);
            if(ADXT_GetErrCode(handles[0])!=-1 || !HostAdxReady())rc=11;
        }
        for(int i=0;i<4;++i) {
            if(handles[i])ADXT_Destroy(handles[i]);
            delete[] work[i];
        }
        if(ShutdownAdx()!=0 || HostAdxReady())if(!rc)rc=8;
        if(ShutdownAdx()!=0 || HostAdxReady())if(!rc)rc=9;
        if(g_soundSystem->Release()!=0 && !rc)rc=10;
        g_soundSystem=nullptr;
        xsdk_log_write("JET2_AUDIO_GAME_INIT_CYCLE cycle=%d rc=%d",cycle,rc);
    }
    const bool joined=HostShutdownAudio();
    const bool again=joined && HostShutdownAudio();
    if(!rc && (!joined || !again))rc=14;
    xsdk_log_write("JET2_AUDIO_GAME_INIT_MIXER_JOIN joined=%d again=%d",int(joined),int(again));
    xsdk_log_write("JET2_AUDIO_GAME_INIT_%s rc=%d",rc?"FAIL":"PASS",rc);
    return rc;
}
