/* Eventi auto-reset per il worker ADX: il risveglio resta pendente se
   arriva prima che il thread entri in attesa. Niente SuspendThread. */
#ifndef JET2_ADX_WAKE_H
#define JET2_ADX_WAKE_H

typedef struct {
    HANDLE wake, done;
} Jet2AdxWake;

static inline void jet2_adx_wake_close(Jet2AdxWake* w) {
    if(w->wake) CloseHandle(w->wake);
    if(w->done) CloseHandle(w->done);
    w->wake=0; w->done=0;
}
static inline int jet2_adx_wake_init(Jet2AdxWake* w) {
    w->wake=CreateEventA(0,0,1,0); // avvio con lavoro da controllare
    w->done=CreateEventA(0,0,0,0);
    if(w->wake && w->done) return 1;
    jet2_adx_wake_close(w);
    return 0;
}
static inline int jet2_adx_wake_kick(Jet2AdxWake* w) {
    return w->wake && SetEvent(w->wake);
}
static inline DWORD jet2_adx_wake_wait(Jet2AdxWake* w,DWORD timeout) {
    return w->wake ? WaitForSingleObject(w->wake,timeout) : (DWORD)-1;
}
static inline int jet2_adx_border_begin(Jet2AdxWake* w) {
    return w->done && ResetEvent(w->done);
}
static inline int jet2_adx_border_ack(Jet2AdxWake* w) {
    return w->done && SetEvent(w->done);
}
static inline int jet2_adx_border_wait(Jet2AdxWake* w,DWORD timeout) {
    return w->done && WaitForSingleObject(w->done,timeout)==0;
}
#endif
