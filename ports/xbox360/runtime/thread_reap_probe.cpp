// Regressione lifecycle dei veri HANDLE/thread nativi, non emula il kernel.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
extern "C" void KernelDrainEndedThreads();
extern "C" unsigned KernelPendingThreadJoins();
extern "C" unsigned KernelActiveThreads();
namespace {
unsigned apc_count=0;
void apc(ULONG_PTR value){apc_count+=unsigned(value);}
DWORD WINAPI quick(void* p){return (DWORD)(uintptr_t)p;}
struct Gate{HANDLE start,done;};
DWORD WINAPI gated(void* p){
    auto* g=static_cast<Gate*>(p);
    if(WaitForSingleObject(g->start,10000)!=WAIT_OBJECT_0)return 9;
    SetEvent(g->done);
    return 17;
}
int fail(const char* label){std::printf("XENON_THREAD_REAP FAIL %s pending=%u active=%u\n",label,KernelPendingThreadJoins(),KernelActiveThreads());return 1;}
}
int run_thread_reap_probe(){
    // Distinguere le risposte ABI realmente generate dal provider:
    // WAIT_FAILED con GetLastError, timeout, APC, evento segnalato.
    SetLastError(0);
    if(WaitForMultipleObjectsEx(0,nullptr,FALSE,0,TRUE)!=WAIT_FAILED||GetLastError()!=ERROR_INVALID_PARAMETER)return fail("zero wait count");
    HANDLE invalid=INVALID_HANDLE_VALUE;
    SetLastError(0);
    if(WaitForSingleObjectEx(invalid,0,FALSE)!=WAIT_FAILED||GetLastError()!=ERROR_INVALID_HANDLE)return fail("invalid wait handle");
    HANDLE event=CreateEventA(nullptr,TRUE,FALSE,nullptr);
    if(!event||WaitForMultipleObjectsEx(MAXIMUM_WAIT_OBJECTS+1,&event,FALSE,0,FALSE)!=WAIT_FAILED||GetLastError()!=ERROR_INVALID_PARAMETER)return fail("wait parameter range");
    if(WaitForSingleObjectEx(event,0,FALSE)!=WAIT_TIMEOUT||!QueueUserAPC(apc,GetCurrentThread(),3)||
       WaitForSingleObjectEx(event,0,TRUE)!=WAIT_IO_COMPLETION||apc_count!=3||
       SleepEx(0,TRUE)!=0||!SetEvent(event)||WaitForSingleObjectEx(event,0,TRUE)!=WAIT_OBJECT_0||!CloseHandle(event))return fail("wait result, APC or event");
    std::puts("XENON_WAIT_ABI PASS: real timeout, APC completion, signaled event, failure and lastError");
    KernelDrainEndedThreads();
    const unsigned baseline=KernelPendingThreadJoins(),active=KernelActiveThreads();
    for(unsigned i=0;i<32;i++){
        HANDLE h=CreateThread(nullptr,0,quick,(void*)(uintptr_t)(i+11),0,nullptr),d=nullptr;
        if(!h||!DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&d,0,FALSE,DUPLICATE_SAME_ACCESS))return fail("create/duplicate");
        if(WaitForSingleObject(d,10000)!=WAIT_OBJECT_0)return fail("wait");
        DWORD code=0;
        if(!GetExitCodeThread(d,&code)||code!=i+11||!CloseHandle(h))return fail("exit/close original");
        // CloseHandle dell'originale raccoglie il pthread; il duplicato
        // conserva record, stato e exit code finche ha un riferimento.
        if(KernelPendingThreadJoins()!=baseline||KernelActiveThreads()!=active||
           WaitForSingleObject(d,0)!=WAIT_OBJECT_0||!GetExitCodeThread(d,&code)||code!=i+11||
           SetThreadPriority(d,1)||ResumeThread(d)!=(DWORD)-1||!CloseHandle(d))return fail("reap with duplicate");
    }
    Gate g{CreateEventA(nullptr,TRUE,FALSE,nullptr),CreateEventA(nullptr,TRUE,FALSE,nullptr)};
    if(!g.start||!g.done)return fail("gate");
    HANDLE h=CreateThread(nullptr,0,gated,&g,0,nullptr);
    if(!h||!CloseHandle(h)||KernelActiveThreads()!=active+1)return fail("close active");
    SetEvent(g.start);
    if(WaitForSingleObject(g.done,10000)!=WAIT_OBJECT_0)std::abort();
    // L'ultimo HANDLE era gia chiuso: il worker non puo fare join di se
    // stesso. Attendere la pubblicazione bounded, poi il drain finale.
    for(unsigned i=0;i<1000&&KernelActiveThreads()!=active;i++)Sleep(1);
    if(KernelActiveThreads()!=active||KernelPendingThreadJoins()!=baseline+1)return fail("ended without handle");
    KernelDrainEndedThreads();
    if(KernelPendingThreadJoins()!=baseline||KernelActiveThreads()!=active)return fail("final drain");
    CloseHandle(g.start);CloseHandle(g.done);
    std::puts("XENON_THREAD_REAP PASS: 32 completed duplicates, final detached-handle drain, exact active/join balance");
    return 0;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_thread_reap_probe();}
#endif
