// CompileFlags: /O2 /Gy
/* CRI ADX middleware threads (ADXM_*): four workers (safe, vsync x2, middleware idle) and the lock level that raises
the calling thread's priority */
#include <xtl.h>
#include "fold_adx_mwin.h"
#include "cri_ext.h"
#ifdef JET2_XBOX360_TARGET
#include "adx_wake.h"
static Jet2AdxWake adxm_events;
static CRITICAL_SECTION adxm_border_section;
static int adxm_sections_ready;
static int adxm_setup_failed;
#define ADX_RUNNING(flag) (__atomic_load_n(&(flag),__ATOMIC_ACQUIRE)==0)
extern Sint32 wxCrsForceUnlock(void);
extern void wxCrsRestoreLock(Sint32);
extern void SVM_Finish(void);
#else
#define ADX_RUNNING(flag) ((flag)==0)
#endif

typedef struct { int prio_lock, prio_safe, prio_vsync, prio_main, prio_mwidle; } ADXM_TPRM;

static CRITICAL_SECTION adxm_lock_section;
volatile unsigned int adxm_lock_owner;   // the thread holding the lock, for wxCrsForceUnlock
extern void HostLogLine(const char *line);   // host/log.cpp

extern void SVM_CallErr1(const char *msg);
extern void SVM_ExecSvrVsync0(void);
extern void SVM_ExecSvrVsync1(void);
extern Sint32 SVM_ExecSvrMwIdle(void);
extern void SVM_Init(void);
#ifdef JET2_XBOX360_TARGET
extern void SVM_SetCbLock(void (*func)(void*),void* obj);
extern void SVM_SetCbUnlock(void (*func)(void*),void* obj);
extern void SVM_SetCbBdr(Sint32 id,void (*func)(void*),void* obj);
#else
extern void SVM_SetCbLock(void (*func)(void), void *obj);
extern void SVM_SetCbUnlock(void (*func)(void), void *obj);
extern void SVM_SetCbBdr(Sint32 id, void (*func)(void), void *obj);
#endif

extern Sint32 adxm_init_level;
extern ADXM_TPRM adxm_save_tprm;
extern Sint32 adxm_lock_level;
extern volatile Sint32 adxm_goto_border_flag;
extern volatile Sint32 adxm_safe_cnt;
extern volatile Sint32 adxm_vsync_cnt;
extern volatile Sint32 adxm_mwidle_cnt;
extern void (*adxm_mwidle_sleep_cb)(void *obj);
extern void *adxm_mwidle_sleep_obj;
extern volatile Sint32 adxm_safe_loop;
extern volatile Sint32 adxm_safe_exit;
extern volatile Sint32 adxm_vsync_loop;
extern volatile Sint32 adxm_vsync_exit;
extern volatile Sint32 adxm_vsync1_loop;
extern volatile Sint32 adxm_vsync1_exit;
extern volatile Sint32 adxm_mwidle_loop;
extern volatile Sint32 adxm_mwidle_exit;
extern HANDLE adxm_safe_thrdhn;
extern DWORD adxm_safe_tid;
extern HANDLE adxm_mwidle_thrdhn;
extern DWORD adxm_vsync_tid;
extern HANDLE adxm_main_thrdhn;
extern DWORD adxm_mwidle_tid;
extern int adxm_cur_prio;
extern HANDLE adxm_vsync_thrdhn;
extern DWORD adxm_vsync1_tid;
extern HANDLE adxm_vsync1_thrdhn;

void __stdcall adxm_safe_proc(void);
void __stdcall adxm_vsync_proc(void);
void __stdcall adxm_vsync1_proc(void);
void __stdcall adxm_mwidle_proc(void);
void adxm_goto_mwidle_border(void);
void adxm_lock(void);
void adxm_unlock(void);

// Address: 0x0013B0A0
// Raising the priority to prio_lock only keeps other threads out on the Xbox's single core. On several cores the lock
// also needs a critical section, or the vsync threads corrupt the shared level and saved priority.
void adxm_lock(void)
{
#ifndef JET2_XBOX360_TARGET
	int prio;
#endif
	EnterCriticalSection(&adxm_lock_section);
	if (adxm_lock_level == 0) {
#ifndef JET2_XBOX360_TARGET
		prio = GetThreadPriority((HANDLE)-2);
		SetThreadPriority((HANDLE)-2, adxm_save_tprm.prio_lock);
		adxm_cur_prio = prio;
		ResumeThread(adxm_safe_thrdhn);
#endif
		adxm_lock_owner = GetCurrentThreadId();
	}
	adxm_lock_level++;
}

// Address: 0x0013B0E0
void adxm_unlock(void)
{
	// ignore an unlock from a thread that doesn't hold the lock (it would release another thread's), log it once
	static int said;
	if (adxm_lock_owner != GetCurrentThreadId()) {
		if (!said) {
			said = 1;
			HostLogLine("ADX unlocked by a thread that does not hold the lock (ignored)");
		}
		return;
	}
	if (--adxm_lock_level == 0) {
		adxm_lock_owner = 0;
#ifndef JET2_XBOX360_TARGET
		SuspendThread(adxm_safe_thrdhn);
		SetThreadPriority((HANDLE)-2, adxm_cur_prio);
#endif
	}
	LeaveCriticalSection(&adxm_lock_section);
}

// Address: 0x0013B110
void adxm_goto_mwidle_border(void)
{
#ifdef JET2_XBOX360_TARGET
    // Se il richiedente possiede la lock ADX, il worker deve poter entrare.
    // Una richiesta dal worker stesso e gia al confine del suo lavoro.
    if(!adxm_events.wake || GetCurrentThreadId()==adxm_mwidle_tid) return;
    Sint32 level=wxCrsForceUnlock();
    EnterCriticalSection(&adxm_border_section);
    int finished=0;
    if(jet2_adx_border_begin(&adxm_events)) {
        __atomic_store_n(&adxm_goto_border_flag,1,__ATOMIC_RELEASE);
        if(jet2_adx_wake_kick(&adxm_events)) {
            const DWORD start=GetTickCount();
            DWORD elapsed=0;
            do {
                if(!jet2_adx_border_wait(&adxm_events,3000-elapsed)) break;
                // Un segnale tardivo dopo un timeout precedente non prova
                // che la richiesta ora pendente sia stata completata.
                if(__atomic_load_n(&adxm_goto_border_flag,__ATOMIC_ACQUIRE)==0) {
                    finished=1;
                    break;
                }
                elapsed=GetTickCount()-start;
            } while(elapsed<3000);
        }
        if(!finished) __atomic_store_n(&adxm_goto_border_flag,0,__ATOMIC_RELEASE);
    }
    LeaveCriticalSection(&adxm_border_section);
    wxCrsRestoreLock(level);
    if(!finished) SVM_CallErr1("ADX: timeout waiting for the idle worker border");
#else
	Sint32 i;
	adxm_goto_border_flag = 1;
	i = 0;
	do {
		SetThreadPriority(adxm_mwidle_thrdhn, adxm_save_tprm.prio_lock);
		ResumeThread(adxm_mwidle_thrdhn);
		if (adxm_goto_border_flag == 0)
			break;
		i++;
	} while (i < 200000000);
	if (i == 200000000)
		SVM_CallErr1("1060102: Internal Error: adxm_goto_mwidle_border");
	SetThreadPriority(adxm_mwidle_thrdhn, adxm_save_tprm.prio_mwidle);
#endif
}

// Address: 0x0013B180
void __stdcall adxm_safe_proc(void)
{
	while (adxm_safe_loop == 0)
		adxm_safe_cnt++;
	adxm_safe_exit = 1;
	ExitThread(0xf0000001);
}

// Address: 0x0013B1C0
// The servers run inside the lock. On the Xbox's single core they never overlapped the game's thread, on several
// cores ADXSJD_ExecServer could read a decoder that ADXSJD_Destroy had just cleared, and crash.
void __stdcall adxm_vsync_proc(void)
{
	while (ADX_RUNNING(adxm_vsync_loop)) {
		D3DDevice_BlockUntilVerticalBlank();
		#ifdef JET2_XBOX360_TARGET
        __atomic_add_fetch(&adxm_vsync_cnt,1,__ATOMIC_RELAXED);
        adxm_lock();
        SVM_ExecSvrVsync0();
        adxm_unlock();
        jet2_adx_wake_kick(&adxm_events);
#else
        adxm_vsync_cnt++;
		EnterCriticalSection(&adxm_lock_section);   // see adxm_vsync_proc
		SVM_ExecSvrVsync0();
		LeaveCriticalSection(&adxm_lock_section);
		ResumeThread(adxm_mwidle_thrdhn);
#endif
		if (adxm_mwidle_sleep_cb != 0)
			adxm_mwidle_sleep_cb(adxm_mwidle_sleep_obj);
	}
	adxm_vsync_exit = 1;
	ExitThread(0xf0000001);
}

// Address: 0x0013B230
void __stdcall adxm_vsync1_proc(void)
{
	while (ADX_RUNNING(adxm_vsync1_loop)) {
		D3DDevice_BlockUntilVerticalBlank();
		#ifdef JET2_XBOX360_TARGET
        __atomic_add_fetch(&adxm_vsync_cnt,1,__ATOMIC_RELAXED);
        adxm_lock();
        SVM_ExecSvrVsync1();
        adxm_unlock();
        jet2_adx_wake_kick(&adxm_events);
#else
        adxm_vsync_cnt++;
		EnterCriticalSection(&adxm_lock_section);   // see adxm_vsync_proc
		SVM_ExecSvrVsync1();
		LeaveCriticalSection(&adxm_lock_section);
		ResumeThread(adxm_mwidle_thrdhn);
#endif
		if (adxm_mwidle_sleep_cb != 0)
			adxm_mwidle_sleep_cb(adxm_mwidle_sleep_obj);
	}
	adxm_vsync1_exit = 1;
	ExitThread(0xf0000001);
}

// Address: 0x0013B2A0
void __stdcall adxm_mwidle_proc(void)
{
#ifdef JET2_XBOX360_TARGET
    jet2_adx_wake_wait(&adxm_events,100);
    while(ADX_RUNNING(adxm_mwidle_loop)) {
        __atomic_add_fetch(&adxm_mwidle_cnt,1,__ATOMIC_RELAXED);
        adxm_lock();
        Sint32 more=SVM_ExecSvrMwIdle();
        Sint32 border=__atomic_exchange_n(&adxm_goto_border_flag,0,__ATOMIC_ACQ_REL);
        adxm_unlock();
        if(border) jet2_adx_border_ack(&adxm_events);
        if(!more || border) {
            if(adxm_mwidle_sleep_cb) adxm_mwidle_sleep_cb(adxm_mwidle_sleep_obj);
            // Il kick che arriva prima della wait non viene perso. Timeout
            // periodico per osservare anche una richiesta di uscita.
            jet2_adx_wake_wait(&adxm_events,100);
        } else Sleep(1);
    }
#else
	while (adxm_mwidle_loop == 0) {
		adxm_mwidle_cnt++;
		if (SVM_ExecSvrMwIdle() == 0 || adxm_goto_border_flag == 1) {
			if (adxm_goto_border_flag == 1) {
				adxm_goto_border_flag = 0;
				SetThreadPriority(adxm_mwidle_thrdhn, adxm_save_tprm.prio_mwidle);
			}
			if (adxm_mwidle_sleep_cb != 0)
				adxm_mwidle_sleep_cb(adxm_mwidle_sleep_obj);
			SuspendThread(adxm_mwidle_thrdhn);
		}
	}
#endif
	adxm_mwidle_exit = 1;
	ExitThread(0xf0000001);
}

#ifdef JET2_XBOX360_TARGET
static DWORD adxm_start_vsync(void* unused) { (void)unused; adxm_vsync_proc(); return 0; }
static DWORD adxm_start_vsync1(void* unused) { (void)unused; adxm_vsync1_proc(); return 0; }
static DWORD adxm_start_idle(void* unused) { (void)unused; adxm_mwidle_proc(); return 0; }
static void adxm_lock_cb(void* unused) { (void)unused; adxm_lock(); }
static void adxm_unlock_cb(void* unused) { (void)unused; adxm_unlock(); }
static void adxm_border_cb(void* unused) { (void)unused; adxm_goto_mwidle_border(); }
#endif

// Address: 0x0013B330
void ADXM_SetupThrd(ADXM_TPRM *tprm)
{
#ifdef JET2_XBOX360_TARGET
    if(adxm_setup_failed) return;
#endif
	if (adxm_init_level == 0) {
		adxm_safe_loop = 0;
		adxm_safe_exit = 0;
		adxm_vsync_loop = 0;
		adxm_vsync_exit = 0;
		adxm_vsync1_loop = 0;
		adxm_vsync1_exit = 0;
		adxm_mwidle_loop = 0;
		adxm_mwidle_exit = 0;
		SVM_Init();
#ifdef JET2_XBOX360_TARGET
        if(!adxm_sections_ready) {
            InitializeCriticalSection(&adxm_lock_section);
            InitializeCriticalSection(&adxm_border_section);
            adxm_sections_ready=1;
        }
        if(!jet2_adx_wake_init(&adxm_events)) {
            adxm_setup_failed=1;
            SVM_CallErr1("ADX: cannot create wake events");
            SVM_Finish();
            return;
        }
#else
		InitializeCriticalSection(&adxm_lock_section);
#endif
#ifdef JET2_XBOX360_TARGET
        SVM_SetCbLock(adxm_lock_cb,0);
        SVM_SetCbUnlock(adxm_unlock_cb,0);
#else
		SVM_SetCbLock(adxm_lock, 0);
		SVM_SetCbUnlock(adxm_unlock, 0);
#endif
		if (tprm == 0) {
			adxm_save_tprm.prio_main = 0;
			adxm_save_tprm.prio_lock = 15;
			adxm_save_tprm.prio_safe = 2;
			adxm_save_tprm.prio_vsync = 1;
			adxm_save_tprm.prio_mwidle = -15;
		} else {
			adxm_save_tprm = *tprm;
		}
#ifdef JET2_XBOX360_TARGET
        // Niente worker safe in busy-loop: la lock ricorsiva verra usata
        // anche dai tre worker reali. I thread nascono sospesi; si avviano
        // soltanto dopo aver allocato tutte le risorse.
        adxm_safe_thrdhn=0;
        adxm_safe_exit=1;
        adxm_vsync_thrdhn=CreateThread(0,0,adxm_start_vsync,0,4,&adxm_vsync_tid);
        adxm_vsync1_thrdhn=CreateThread(0,0,adxm_start_vsync1,0,4,&adxm_vsync1_tid);
        adxm_mwidle_thrdhn=CreateThread(0,0,adxm_start_idle,0,4,&adxm_mwidle_tid);
        HANDLE workers[3]={adxm_vsync_thrdhn,adxm_vsync1_thrdhn,adxm_mwidle_thrdhn};
        int resumed[3]={0,0,0};
        int ok=workers[0] && workers[1] && workers[2];
        if(ok) for(int i=0;i<3;++i) {
            resumed[i]=ResumeThread(workers[i])!=(DWORD)-1;
            if(!resumed[i]) { ok=0; break; }
        }
        if(!ok) {
            // Evita una seconda inizializzazione mentre possono esistere
            // worker parziali. Rilascia eventi solo se nessun thread li usa.
            adxm_setup_failed=1;
            __atomic_store_n(&adxm_vsync_loop,1,__ATOMIC_RELEASE);
            __atomic_store_n(&adxm_vsync1_loop,1,__ATOMIC_RELEASE);
            __atomic_store_n(&adxm_mwidle_loop,1,__ATOMIC_RELEASE);
            jet2_adx_wake_kick(&adxm_events);
            int all_done=1;
            for(int i=0;i<3;++i) if(workers[i]) {
                if(!resumed[i]) resumed[i]=ResumeThread(workers[i])!=(DWORD)-1;
                if(resumed[i] && WaitForSingleObject(workers[i],3000)==0) CloseHandle(workers[i]);
                else all_done=0;
            }
            if(all_done) {
                adxm_vsync_thrdhn=adxm_vsync1_thrdhn=adxm_mwidle_thrdhn=0;
                jet2_adx_wake_close(&adxm_events);
                SVM_SetCbLock(0,0);
                SVM_SetCbUnlock(0,0);
                SVM_Finish();
            }
            SVM_CallErr1("ADX: cannot create/start workers");
            return;
        }
        adxm_main_thrdhn=(HANDLE)-2;
#else
		adxm_safe_thrdhn = CreateThread(0, 0, (void *)adxm_safe_proc, 0, 4, &adxm_safe_tid);
		SetThreadPriority(adxm_safe_thrdhn, adxm_save_tprm.prio_safe);
		SetThreadPriorityBoost(adxm_safe_thrdhn, 1);
		adxm_vsync_thrdhn = CreateThread(0, 0, (void *)adxm_vsync_proc, 0, 4, &adxm_vsync_tid);
		SetThreadPriority(adxm_vsync_thrdhn, adxm_save_tprm.prio_vsync);
		SetThreadPriorityBoost(adxm_vsync_thrdhn, 1);
		adxm_vsync1_thrdhn = CreateThread(0, 0, (void *)adxm_vsync1_proc, 0, 4, &adxm_vsync1_tid);
		SetThreadPriority(adxm_vsync1_thrdhn, adxm_save_tprm.prio_vsync);
		SetThreadPriorityBoost(adxm_vsync1_thrdhn, 1);
		adxm_mwidle_thrdhn = CreateThread(0, 0, (void *)adxm_mwidle_proc, 0, 4, &adxm_mwidle_tid);
		SetThreadPriority(adxm_mwidle_thrdhn, adxm_save_tprm.prio_mwidle);
		SetThreadPriorityBoost(adxm_mwidle_thrdhn, 1);
		adxm_main_thrdhn = (HANDLE)-2;
		ResumeThread(adxm_vsync_thrdhn);
		ResumeThread(adxm_vsync1_thrdhn);
		ResumeThread(adxm_mwidle_thrdhn);
		SetThreadPriorityBoost((HANDLE)-2, 1);
#endif
#ifdef JET2_XBOX360_TARGET
        SVM_SetCbBdr(5,adxm_border_cb,0);
#else
		SVM_SetCbBdr(5, adxm_goto_mwidle_border, 0);
#endif
	}
	adxm_init_level++;
}

#ifdef JET2_XBOX360_TARGET
// Da chiamare quando il motore termina e non esegue piu chiamate CRI.
// I worker escono dai punti cooperativi; non si sospendono thread arbitrari.
int HostAdxReady(void) {
    return adxm_init_level>0 && !adxm_setup_failed && adxm_vsync_thrdhn && adxm_vsync1_thrdhn && adxm_mwidle_thrdhn;
}
int HostAdxStopWorkers(void) {
    if(!adxm_init_level) return !adxm_setup_failed;
    __atomic_store_n(&adxm_vsync_loop,1,__ATOMIC_RELEASE);
    __atomic_store_n(&adxm_vsync1_loop,1,__ATOMIC_RELEASE);
    __atomic_store_n(&adxm_mwidle_loop,1,__ATOMIC_RELEASE);
    jet2_adx_wake_kick(&adxm_events);
    HANDLE* workers[]={&adxm_vsync_thrdhn,&adxm_vsync1_thrdhn,&adxm_mwidle_thrdhn};
    int done=1;
    for(int i=0;i<3;++i) if(*workers[i]) {
        if(WaitForSingleObject(*workers[i],3000)==0) {
            CloseHandle(*workers[i]);*workers[i]=0;
        } else done=0;
    }
    if(!done) {
        adxm_setup_failed=1;
        SVM_CallErr1("ADX: worker shutdown timeout");
        return 0;
    }
    jet2_adx_wake_close(&adxm_events);
    return 1;
}
// Dopo ADXT_Finish (che chiama gia SVM_Finish) si possono rimuovere
// i callback di lock; fino ad allora ADXCRS li usa durante la distruzione.
int HostAdxShutdown(void) {
    if(!HostAdxStopWorkers()) return 0;
    SVM_SetCbLock(0,0);SVM_SetCbUnlock(0,0);
    adxm_init_level=0;
    return 1;
}
#endif

// Address: 0x0025EF88
Sint32 adxm_init_level = 0;

// Address: 0x0025EF8C
ADXM_TPRM adxm_save_tprm = {0};

// Address: 0x0025EFA0
Sint32 adxm_lock_level = 0;

// Address: 0x0025EFA4
volatile Sint32 adxm_goto_border_flag = 0;

// Address: 0x0025EFA8
volatile Sint32 adxm_safe_cnt = 0;

// Address: 0x0025EFAC
volatile Sint32 adxm_vsync_cnt = 0;

// Address: 0x0025EFB0
volatile Sint32 adxm_mwidle_cnt = 0;

// Address: 0x0025EFB4
Sint32 adxm_mwidle_exec_flag = 0;

// Address: 0x0025EFB8
void (*adxm_mwidle_sleep_cb)(void *obj) = 0;


// Address: 0x0025EFBC
void * adxm_mwidle_sleep_obj = 0;

// Address: 0x0025EFC0
volatile Sint32 adxm_safe_loop = 0;

// Address: 0x0025EFC4
volatile Sint32 adxm_safe_exit = 0;

// Address: 0x0025EFC8
volatile Sint32 adxm_vsync_loop = 0;

// Address: 0x0025EFCC
volatile Sint32 adxm_vsync_exit = 0;

// Address: 0x0025EFD0
volatile Sint32 adxm_vsync1_loop = 0;

// Address: 0x0025EFD4
volatile Sint32 adxm_vsync1_exit = 0;

// Address: 0x0025EFD8
volatile Sint32 adxm_mwidle_loop = 0;

// Address: 0x0025EFDC
volatile Sint32 adxm_mwidle_exit = 0;










