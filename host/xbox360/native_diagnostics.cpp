// Logger Xbox 360: non collega il crash reporter/UI desktop.
// xsdk inizializza il proprio log prima dei costruttori del titolo.
#include "../host.h"
#include "../posix/sys.h"
#include <xsdk/log.h>
#include <unwind.h>
#include <unistd.h>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <pthread.h>

#ifndef JET2_DIAGNOSTICS_HOST_TEST
// xsdk.ld: ELF/XEX della title image parte da 0x82000000, .jit end dopo le sezioni caricate.
extern "C" char xsdk_jit_end[];
#endif
namespace sys {
#ifdef JET2_DIAGNOSTICS_HOST_TEST
char* const image=nullptr;
#else
char* const image=reinterpret_cast<char*>(std::uintptr_t{0x82000000});
#endif
namespace {
struct Trace { void** frames; int capacity,count; };
_Unwind_Reason_Code trace_ip(_Unwind_Context* context,void* opaque) {
    auto& t=*static_cast<Trace*>(opaque);
    if(t.count>=t.capacity)return _URC_END_OF_STACK;
    const auto ip=_Unwind_GetIP(context);
    if(!ip)return _URC_END_OF_STACK;
    t.frames[t.count++]=reinterpret_cast<void*>(static_cast<std::uintptr_t>(ip));
    return t.count>=t.capacity?_URC_END_OF_STACK:_URC_NO_REASON;
}
}
int Backtrace(void** frames,int most) {
    if(!frames||most<=0)return 0;
    Trace trace{frames,most,0};
    (void)_Unwind_Backtrace(trace_ip,&trace);
    return trace.count;
}
static void PlaceText(void* address,char* text,std::size_t capacity) {
    const auto ip=reinterpret_cast<std::uintptr_t>(address);
#ifndef JET2_DIAGNOSTICS_HOST_TEST
    const auto start=reinterpret_cast<std::uintptr_t>(image),end=reinterpret_cast<std::uintptr_t>(xsdk_jit_end);
    if(ip>=start&&ip<end) {
        std::snprintf(text,capacity,"image+0x%llx",static_cast<unsigned long long>(ip-start));
        return;
    }
#endif
    std::snprintf(text,capacity,"external 0x%llx",static_cast<unsigned long long>(ip));
}
std::string Place(void* address) {
    char text[48]{};
    PlaceText(address,text,sizeof(text));
    return text;
}
Machine ThisMachine() {
    const auto threads=sysconf(_SC_NPROCESSORS_ONLN),page_bytes=sysconf(_SC_PAGESIZE),pages=sysconf(_SC_PHYS_PAGES);
    return Machine{"Xbox 360 target (xsdk)","Xenon PowerPC",
        threads>=1&&threads<=std::numeric_limits<int>::max()?static_cast<int>(threads):0,
        pages>0&&page_bytes>0?double(pages)*double(page_bytes)/1073741824.0:0};
}
void Start() {
    // xsdk ha già inizializzato clock, TLS, log, pthread. Registra una volta i servizi effettivi.
    static std::atomic<bool> announced{false};
    if(!announced.exchange(true)){
        const auto m=ThisMachine();
        HostLog("Jet2 runtime: %s, %s, hardware threads=%d, RAM %.1f GiB",m.system.c_str(),m.processor.c_str(),m.threads,m.memory);
    }
}
// Non installiamo un finto OnCrash: xsdk gestisce gli errori fatali del kernel,
// HostFatal riporta stack del thread chiamante. Il backtrace async/di altri
// thread non è supportato da questo port.
}
namespace {
constexpr unsigned event_capacity=512,event_width=192,log_width=512;
struct Event { std::uint64_t seq;char text[event_width];};
Event events[event_capacity]{};
std::uint64_t last_event=0;
pthread_mutex_t event_lock=PTHREAD_MUTEX_INITIALIZER;
std::atomic<std::uint32_t> frame_count{0};
void format(char* out,std::size_t capacity,const char* fmt,va_list args) {
    if(!capacity)return;
    const int n=fmt?std::vsnprintf(out,capacity,fmt,args):-1;
    if(n<0)std::snprintf(out,capacity,"%s","(invalid log format)");
    else if(static_cast<std::size_t>(n)>=capacity&&capacity>=4)std::memcpy(out+capacity-4,"...",4);
    out[capacity-1]=0;
}
void record(const char* type,const char* fmt,va_list args) {
    char line[event_width]{};
    const auto now=sys::Nanoseconds();
    int head=std::snprintf(line,sizeof(line),"%llu [%s] ",static_cast<unsigned long long>(now/1000000),type);
    if(head<0||std::size_t(head)>=sizeof(line))return;
    format(line+head,sizeof(line)-std::size_t(head),fmt,args);
    if(pthread_mutex_lock(&event_lock)!=0)std::abort();
    const auto seq=++last_event;
    auto& entry=events[(seq-1)%event_capacity];
    entry.seq=seq; std::memcpy(entry.text,line,sizeof(line));
    if(pthread_mutex_unlock(&event_lock)!=0)std::abort();
}
// Non tenere event_lock mentre si scrive nel log: niente inversione tra lock.
template<class Sink> void recorded(Sink sink) {
    if(pthread_mutex_trylock(&event_lock)!=0){sink("flight recorder unavailable: lock busy");return;}
    const auto end=last_event,begin=end>event_capacity?end-event_capacity+1:1;
    if(pthread_mutex_unlock(&event_lock)!=0)std::abort();
    sink("flight recorder (latest bounded events, timestamp in monotonic ms):");
    for(auto seq=begin;seq<=end;++seq){
        char text[event_width]{};
        if(pthread_mutex_trylock(&event_lock)!=0){sink("flight recorder interrupted: lock busy");break;}
        const auto& entry=events[(seq-1)%event_capacity];
        const bool present=entry.seq==seq;
        if(present)std::memcpy(text,entry.text,sizeof(text));
        if(pthread_mutex_unlock(&event_lock)!=0)std::abort();
        if(present)sink(text);
    }
}
void frames_log(void* const* frames,int count) {
    for(int i=0;i<count;i++){
        char place[48]{};
        sys::PlaceText(frames[i],place,sizeof(place));
        HostLog("  %p %s",frames[i],place);
    }
}
}
char g_card[128]{};
void HostLog(const char* fmt,...) {
    char line[log_width]{};
    va_list args;va_start(args,fmt);format(line,sizeof(line),fmt,args);va_end(args);
    xsdk_log_write("%s",line);
}
extern "C" void HostLogLine(const char* line) {
    HostLog("%s",line?line:"");
}
void HostEvent(const char* fmt,...) {
    va_list args;va_start(args,fmt);record("host",fmt,args);va_end(args);
}
void HostGameEvent(const char* fmt,...) {
    va_list args;va_start(args,fmt);record("game",fmt,args);va_end(args);
}
void HostFrameRecord() {
    const auto frame=frame_count.fetch_add(1,std::memory_order_relaxed)+1;
    HostEvent("present frame %llu",static_cast<unsigned long long>(frame));
}
void HostLogEnded(const char* why) {HostLog("ended: %s",why?why:"");}
void HostMachine(char* text,std::size_t size) {
    if(!text||!size)return;
    const auto m=sys::ThisMachine();
    if(m.threads>0&&m.memory>0)
        std::snprintf(text,size,"%s; %s; %s, %d hardware threads; RAM %.1f GiB",g_card[0]?g_card:"GPU not identified",
                      m.system.c_str(),m.processor.c_str(),m.threads,m.memory);
    else std::snprintf(text,size,"%s; %s; machine statistics incomplete",g_card[0]?g_card:"GPU not identified",m.system.c_str());
}
extern "C" void HostLogStack(const char* why) {
    HostLog("%s",why?why:"stack");
    void* frames[32]{};
    const auto count=sys::Backtrace(frames,32);
    if(count)frames_log(frames,count);
    else HostLog("  current-thread unwind unavailable");
}
void HostDumpThread(void* thread) {
    extern int KernelFrames(void*,void**,int);
    void* frames[32]{};
    const int count=KernelFrames(thread,frames,32);
    if(count)frames_log(frames,count);
    else HostLog("  cross-thread unwind not supported on Xbox 360");
}
void HostDumpOtherThreads() {
    extern void KernelOtherThreads(void(*)(void*,unsigned,int));
    KernelOtherThreads([](void* thread,unsigned id,int suspended){
        HostLog("thread %u, suspended %d:",id,suspended);HostDumpThread(thread);
    });
}
void HostLogCopy(FILE* out) {
    if(!out)return;
    // Copia solo una coda limitata del log nativo; mai seguire un file che cresce.
    constexpr long max_log=256*1024;
    if(const char* path=xsdk_log_path()){
        if(FILE* input=std::fopen(path,"rb")){
            if(std::fseek(input,0,SEEK_END)==0){
                const long end=std::ftell(input);
                const long start=end>max_log?end-max_log:0;
                if(end>=0&&std::fseek(input,start,SEEK_SET)==0){
                    long left=end-start;char buffer[1024];
                    while(left>0){
                        const auto want=left<long(sizeof(buffer))?std::size_t(left):sizeof(buffer);
                        const auto read=std::fread(buffer,1,want,input);
                        if(!read)break;
                        if(std::fwrite(buffer,1,read,out)!=read)break;
                        left-=static_cast<long>(read);
                    }
                }
            }
            std::fclose(input);
        }
    }
    recorded([out](const char* line){std::fprintf(out,"%s\n",line);});
}
[[noreturn]] void HostFatal(const char* fmt,...) {
    char line[log_width]{};
    va_list args;va_start(args,fmt);format(line,sizeof(line),fmt,args);va_end(args);
    HostLog("FATAL: %s",line);
    HostLogStack("current thread:");
    recorded([](const char* entry){xsdk_log_write("%s",entry);});
    _exit(1); // come ExitProcess del port, non continuare con state corrotto.
    std::abort();
}
bool HostSpecs() {
    // Benchmark/autotuning desktop non implementato nella configurazione fissa target.
    return false;
}
void HostCrashTest(const char* how) {
    // Non fingere un crash test della piattaforma. Le modalità desktop non
    // sono supportate; log una volta se la variabile diagnostica lo chiede.
    static std::atomic<bool> told{false};
    if(!told.exchange(true))HostLog("desktop crash injection unsupported on Xbox 360: %s",how?how:"");
}
