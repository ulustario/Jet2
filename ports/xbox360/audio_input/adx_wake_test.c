/* Verifica deterministica della politica eventi auto-reset con mock.
   Non riproduce audio e non esegue thread reali. */
#include <assert.h>
#include <stdint.h>
typedef void* HANDLE;
typedef uint32_t DWORD;
typedef struct { int set,live; } MockEvent;
static MockEvent pool[2];
static int allocated, fail_at=-1;
static HANDLE CreateEventA(void* s,int manual,int signaled,const char* name) {
    (void)s; (void)name;
    assert(!manual);
    if(allocated==fail_at) return 0;
    assert(allocated<2);
    pool[allocated]=(MockEvent){signaled,1};
    return &pool[allocated++];
}
static int CloseHandle(HANDLE h) { ((MockEvent*)h)->live=0; return 1; }
static int SetEvent(HANDLE h) { MockEvent* e=h; assert(e->live); e->set=1;return 1; }
static int ResetEvent(HANDLE h) { MockEvent* e=h; assert(e->live);e->set=0;return 1; }
static DWORD WaitForSingleObject(HANDLE h,DWORD ms) {
    MockEvent* e=h; assert(e->live); (void)ms;
    if(!e->set) return 258;
    e->set=0;
    return 0;
}
#include "../../../src/CRI/adx_wake.h"
int main(void) {
    Jet2AdxWake w={0};
    assert(jet2_adx_wake_init(&w));
    assert(jet2_adx_wake_wait(&w,0)==0); // avvio
    assert(jet2_adx_wake_wait(&w,0)==258);
    assert(jet2_adx_wake_kick(&w)); // risveglio prima della wait
    assert(jet2_adx_wake_kick(&w)); // eventi duplicati coalescono
    assert(jet2_adx_wake_wait(&w,0)==0);
    assert(jet2_adx_wake_wait(&w,0)==258);
    assert(jet2_adx_border_begin(&w));
    assert(!jet2_adx_border_wait(&w,0));
    assert(jet2_adx_border_ack(&w));
    assert(jet2_adx_border_wait(&w,0));
    assert(jet2_adx_border_ack(&w));
    assert(jet2_adx_border_begin(&w)); // azzera ack stantio
    assert(!jet2_adx_border_wait(&w,0));
    jet2_adx_wake_close(&w); assert(!w.wake && !w.done);
    assert(!pool[0].live && !pool[1].live);
    allocated=0;fail_at=1;
    assert(!jet2_adx_wake_init(&w)); // secondo evento fallisce: cleanup primo
    assert(!w.wake && !w.done && !pool[0].live);
    return 0;
}
