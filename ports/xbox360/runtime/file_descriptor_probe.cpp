// Regressione descriptor nativi xsdk (32 FILE_SLOTS nel pin corrente).
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" void KernelFileHandleStats(unsigned*,unsigned*,unsigned*);
extern "C" void KernelFilePressureStats(unsigned*,unsigned*);
namespace {
struct Stats {unsigned handles=0,descriptors=0,errors=0;};
Stats stats(){Stats s;KernelFileHandleStats(&s.handles,&s.descriptors,&s.errors);return s;}
bool same(Stats a,Stats b){return a.handles==b.handles&&a.descriptors==b.descriptors&&a.errors==b.errors;}
int fail(const char* label){std::printf("XENON_FILE_DESCRIPTORS FAIL %s last=%u\n",label,GetLastError());return 1;}
struct Work {HANDLE file,go;std::array<std::atomic<unsigned>,128>* seen;};
DWORD WINAPI consume(void* p){
    auto* w=static_cast<Work*>(p);
    if(WaitForSingleObject(w->go,10000)!=WAIT_OBJECT_0)return 1;
    for(unsigned i=0;i<129;i++){
        unsigned char value=0;DWORD done=0;
        if(!ReadFile(w->file,&value,1,&done,nullptr))return 2;
        if(!done)return 0;
        if(value>=128)return 3;
        ++(*w->seen)[value];
        if((i&7)==0)Sleep(0);
    }
    return 4;
}
}
int run_file_descriptor_probe(){
#ifdef JET2_NATIVE_SERVICES_HOST_AUDIT
    const wchar_t* name=L"jet2_descriptor_probe.bin";
#else
    const wchar_t* name=L"game:/jet2_descriptor_probe.bin";
#endif
    const Stats base=stats();
    unsigned initialPeak=0,initialExhausted=0;
    KernelFilePressureStats(&initialPeak,&initialExhausted);
    HANDLE h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,CREATE_NEW,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return fail("fixture create");
    unsigned char data[128];for(unsigned i=0;i<128;i++)data[i]=static_cast<unsigned char>(i);
    DWORD written=0;
    if(!WriteFile(h,data,sizeof(data),&written,nullptr)||written!=sizeof(data)||!FlushFileBuffers(h)||!CloseHandle(h))return fail("fixture write");
    if(!same(stats(),base))return fail("fixture baseline");
    unsigned cap=0;
    for(unsigned iteration=0;iteration<12;iteration++){
        std::array<HANDLE,33> opened{};
        unsigned count=0;
        for(;count<opened.size();count++){
            HANDLE f=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
            if(f==INVALID_HANDLE_VALUE)break;
            opened[count]=f;
        }
#ifndef JET2_NATIVE_SERVICES_HOST_AUDIT
        if(!count||count>32||GetLastError()!=ERROR_TOO_MANY_OPEN_FILES)return fail("xsdk FILE_SLOTS cap");
#endif
        if(!count)return fail("open pool");
        cap=count;
        const Stats busy=stats();
        if(busy.handles!=base.handles+count||busy.descriptors!=base.descriptors+count)return fail("actual descriptor accounting");
        if(!CloseHandle(opened[0]))return fail("release one");
        opened[0]=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        if(opened[0]==INVALID_HANDLE_VALUE)return fail("recover slot");
        for(unsigned i=0;i<count;i++)if(!CloseHandle(opened[i]))return fail("close pool");
        if(!same(stats(),base))return fail("repeated pool baseline");
    }
    unsigned peak=0,exhausted=0;
    KernelFilePressureStats(&peak,&exhausted);
    if(peak<base.descriptors+cap)return fail("peak descriptor accounting");
#ifndef JET2_NATIVE_SERVICES_HOST_AUDIT
    if(exhausted-initialExhausted!=12)return fail("EMFILE accounting");
#endif
    // Due duplicati dello stesso File: ogni byte del cursore deve essere
    // consumato una volta anche quando due thread leggono in parallelo.
    h=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    HANDLE dup=nullptr,go=CreateEventA(nullptr,TRUE,FALSE,nullptr);
    if(h==INVALID_HANDLE_VALUE||!go||!DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&dup,0,FALSE,DUPLICATE_SAME_ACCESS))return fail("duplicate");
    auto both=stats();
    if(both.handles!=base.handles+2||both.descriptors!=base.descriptors+1)return fail("shared descriptor");
    std::array<std::atomic<unsigned>,128> seen{};
    Work work[2]{{h,go,&seen},{dup,go,&seen}};
    HANDLE threads[2]{CreateThread(nullptr,0,consume,&work[0],0,nullptr),CreateThread(nullptr,0,consume,&work[1],0,nullptr)};
    if(!threads[0]||!threads[1])std::abort();
    SetEvent(go);
    for(auto thread:threads){
        DWORD code=0;
        if(WaitForSingleObject(thread,10000)!=WAIT_OBJECT_0)std::abort();
        if(!GetExitCodeThread(thread,&code)||code||!CloseHandle(thread))return fail("consume");
    }
    for(auto& n:seen)if(n.load()!=1)return fail("shared cursor duplicate/read loss");
    if(!CloseHandle(h)||!CloseHandle(dup)||!CloseHandle(go)||!same(stats(),base)||!DeleteFileW(name))
        return fail("final ownership baseline");
#ifdef JET2_NATIVE_SERVICES_HOST_AUDIT
    std::printf("XENON_FILE_DESCRIPTORS PASS: host opened %u (no xsdk cap claim), 12 cycles recovery, exact shared cursor and baseline\n",cap);
#else
    std::printf("XENON_FILE_DESCRIPTORS PASS: xsdk available file slots %u, 12 cycles exhaustion/recovery, exact shared cursor and baseline\n",cap);
#endif
    std::printf("XENON_FILE_PRESSURE PASS: tracked peak %u, exhaustion events %u (stdio/dirent not counted as slots)\n",peak,exhausted-initialExhausted);
    return 0;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_file_descriptor_probe();}
#endif
