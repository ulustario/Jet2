// Link dei sorgenti reali ADX, mock API OS basate su thread POSIX/eventi.
// Solo contatori e callback sintetici: nessun dato musicale.
#define _POSIX_C_SOURCE 200809L
#include "adx_mock/xtl.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <errno.h>
#include <time.h>

typedef struct {
    pthread_mutex_t lock;pthread_cond_t condition;
    int kind,signaled,started,finished;
    pthread_t thread;LPTHREAD_START_ROUTINE run;void* context;DWORD id;
} Object;
static atomic_uint next_id=1;
static _Thread_local DWORD thread_id;
static atomic_int live,errors,idle_count,slow,entered;
static int lock_calls;
static void (*lock_cb)(void*),(*unlock_cb)(void*);
static Object* object(int kind) {
    Object* o=calloc(1,sizeof *o);assert(o);o->kind=kind;
    assert(!pthread_mutex_init(&o->lock,0));assert(!pthread_cond_init(&o->condition,0));
    ++live;return o;
}
static void mark_finished(void* raw) {
    Object* o=raw;pthread_mutex_lock(&o->lock);
    o->finished=1;pthread_cond_broadcast(&o->condition);pthread_mutex_unlock(&o->lock);
}
static void* worker(void* raw) {
    Object* o=raw;thread_id=o->id;
    pthread_mutex_lock(&o->lock);
    while(!o->started)pthread_cond_wait(&o->condition,&o->lock);
    pthread_mutex_unlock(&o->lock);
    pthread_cleanup_push(mark_finished,o);
    o->run(o->context);
    pthread_cleanup_pop(1);
    return 0;
}
DWORD GetCurrentThreadId(void) { if(!thread_id) thread_id=atomic_fetch_add(&next_id,1);return thread_id; }
DWORD GetTickCount(void) { struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (DWORD)(t.tv_sec*1000+t.tv_nsec/1000000); }
void Sleep(DWORD ms) { struct timespec t={ms/1000,(ms%1000)*1000000L};while(nanosleep(&t,&t) && errno==EINTR){} }
void D3DDevice_BlockUntilVerticalBlank(void) { Sleep(8); }
void InitializeCriticalSection(CRITICAL_SECTION* c) {
    pthread_mutexattr_t a;assert(!pthread_mutexattr_init(&a));
    assert(!pthread_mutexattr_settype(&a,PTHREAD_MUTEX_RECURSIVE));
    assert(!pthread_mutex_init(c,&a));pthread_mutexattr_destroy(&a);
}
void EnterCriticalSection(CRITICAL_SECTION* c) { assert(!pthread_mutex_lock(c)); }
void LeaveCriticalSection(CRITICAL_SECTION* c) { assert(!pthread_mutex_unlock(c)); }
HANDLE CreateEventA(void* s,BOOL manual,BOOL signaled,const char* name) {
    (void)s;(void)name;assert(!manual);Object* o=object(0);o->signaled=signaled;return o;
}
BOOL SetEvent(HANDLE h) {
    Object* o=h;pthread_mutex_lock(&o->lock);o->signaled=1;
    pthread_cond_signal(&o->condition);pthread_mutex_unlock(&o->lock);return 1;
}
BOOL ResetEvent(HANDLE h) { Object* o=h;pthread_mutex_lock(&o->lock);o->signaled=0;pthread_mutex_unlock(&o->lock);return 1; }
DWORD WaitForSingleObject(HANDLE h,DWORD ms) {
    Object* o=h;struct timespec t;clock_gettime(CLOCK_REALTIME,&t);
    t.tv_sec+=ms/1000;t.tv_nsec+=(ms%1000)*1000000L;
    if(t.tv_nsec>=1000000000L) {++t.tv_sec;t.tv_nsec-=1000000000L;}
    pthread_mutex_lock(&o->lock);int error=0;
    while(!(o->kind?o->finished:o->signaled) && !error) {
        error=ms==INFINITE?pthread_cond_wait(&o->condition,&o->lock):
                         pthread_cond_timedwait(&o->condition,&o->lock,&t);
    }
    const int ok=o->kind?o->finished:o->signaled;
    if(ok && !o->kind)o->signaled=0;
    pthread_mutex_unlock(&o->lock);
    return ok?0:258;
}
HANDLE CreateThread(void* s,DWORD stack,LPTHREAD_START_ROUTINE run,void* context,DWORD flags,DWORD* id) {
    (void)s;(void)stack;Object* o=object(1);o->run=run;o->context=context;
    o->id=atomic_fetch_add(&next_id,1);*id=o->id;o->started=!(flags&4);
    assert(!pthread_create(&o->thread,0,worker,o));return o;
}
DWORD ResumeThread(HANDLE h) {
    Object* o=h;pthread_mutex_lock(&o->lock);DWORD previous=!o->started;
    o->started=1;pthread_cond_signal(&o->condition);pthread_mutex_unlock(&o->lock);return previous;
}
void ExitThread(DWORD result) { pthread_exit((void*)(uintptr_t)result); }
BOOL CloseHandle(HANDLE h) {
    Object* o=h;if(o->kind)assert(!pthread_join(o->thread,0));
    pthread_cond_destroy(&o->condition);pthread_mutex_destroy(&o->lock);free(o);--live;return 1;
}
// Gli originali provengono dal file globals/asm della ricostruzione.
HANDLE adxm_safe_thrdhn,adxm_mwidle_thrdhn,adxm_vsync_thrdhn,adxm_main_thrdhn,adxm_vsync1_thrdhn;
DWORD adxm_safe_tid,adxm_vsync_tid,adxm_mwidle_tid,adxm_vsync1_tid;
int adxm_cur_prio;
void HostLogLine(const char* line) { (void)line; }
void SVM_CallErr1(const char* msg) { (void)msg;++errors; }
void SVM_ExecSvrVsync0(void) {}
void SVM_ExecSvrVsync1(void) {}
int SVM_ExecSvrMwIdle(void) {
    ++idle_count;
    if(atomic_exchange(&slow,0)) {
        atomic_store(&entered,1);
        Sleep(3300);
        atomic_store(&entered,0);
    }
    return 0;
}
void SVM_Init(void) {}
void SVM_Finish(void) {}
void SVM_SetCbLock(void(*cb)(void*),void* obj) {(void)obj;lock_cb=cb;}
void SVM_SetCbUnlock(void(*cb)(void*),void* obj) {(void)obj;unlock_cb=cb;}
void SVM_SetCbBdr(int id,void(*cb)(void*),void* obj) {(void)obj;assert(id==5 && cb);}
void SVM_Lock(void) { assert(lock_cb);lock_cb(0);++lock_calls; }
void SVM_Unlock(void) { assert(unlock_cb);--lock_calls;unlock_cb(0); }
typedef struct {int prio_lock,prio_safe,prio_vsync,prio_main,prio_mwidle;} ADXM_TPRM;
extern void ADXM_SetupThrd(ADXM_TPRM*);
extern void adxm_goto_mwidle_border(void);
extern int HostAdxShutdown(void);
extern int HostAdxStopWorkers(void);
extern int HostAdxReady(void);
extern int adxm_lock_level;
extern volatile unsigned int adxm_lock_owner;
int main(void) {
    ADXM_SetupThrd(0);
    assert(live==5 && errors==0 && HostAdxReady());
    SVM_Lock();SVM_Lock();
    adxm_goto_mwidle_border();
    assert(lock_calls==2 && adxm_lock_level==2 && adxm_lock_owner==GetCurrentThreadId());
    SVM_Unlock();SVM_Unlock();
    assert(errors==0 && idle_count>0);
    atomic_store(&slow,1);
    for(int i=0;i<100 && !entered;++i) Sleep(10);
    assert(entered);
    const DWORD start=GetTickCount();adxm_goto_mwidle_border();
    assert(errors==1 && GetTickCount()-start>=2800 && GetTickCount()-start<5000);
    while(entered)Sleep(10);
    adxm_goto_mwidle_border();assert(errors==1);
    assert(HostAdxStopWorkers() && live==0 && !HostAdxReady());
    // La lock resta disponibile durante ADXT_Finish, che precede finalize.
    SVM_Lock();SVM_Unlock();
    assert(HostAdxShutdown() && live==0 && !lock_cb && !unlock_cb);
    return 0;
}
