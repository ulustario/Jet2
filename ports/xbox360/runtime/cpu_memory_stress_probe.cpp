// Test sintetico del runtime nativo, non benchmark del gioco.
// Capacità tratte dalle dichiarazioni originali; densità e payload sono scenari di test.
#include <windows.h>
#include <array>
#include <vector>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>
#include "../../../host/xbox360/game_heap.hpp"

#undef VirtualAlloc
#undef VirtualFree
extern "C" void* VirtualAlloc(void*,size_t,DWORD,DWORD);
extern "C" BOOL VirtualFree(void*,size_t,DWORD);
extern "C" bool HostOwns(const void*);
extern "C" void HostHeapCheck(void(*)(const char*));
void WideOwnSized(const void*,void*,size_t);
std::size_t WideOwnershipTrackedCount();

namespace {
using namespace jet2::xbox360;
constexpr unsigned action_count=7668;
constexpr unsigned stage_min=0xec, stage_max=0x10ec;
constexpr unsigned mission_min=0x12b2, mission_max=0x13b2;
constexpr unsigned stage_capacity=stage_max-stage_min+1; // 4097 inclusivi
constexpr unsigned mission_capacity=mission_max-mission_min+1; // 257 inclusivi
constexpr unsigned frames=24;
constexpr unsigned players=4;
constexpr size_t walker_bytes=0xcc,bird_bytes=0xd0;
constexpr size_t stage_sizes[]={0xb8,0xf0,0x1d0};
constexpr size_t mib=1024*1024;
static_assert(stage_max<action_count&&mission_max<action_count);
struct Profile {unsigned people,stage,mission;size_t bytes;};
constexpr Profile profiles[]={{128,256,64,2*mib},{512,1024,128,8*mib},
    {1024,stage_capacity,mission_capacity,16*mib}};
struct Node {
    Node* next=nullptr;
    unsigned id=0,kind=0,distance=0,flags=0,visibility=0,state=0;
    uint32_t value=0;
};
static_assert(sizeof(Node)<=walker_bytes);
struct Counters {
    uint64_t ticks=0,nearest=0,flee=0,draw=0,shadow=0,outline=0,objects=0;
    uint32_t checksum=0;
};
char heap_text[240]{};
void report(const char* line){std::snprintf(heap_text,sizeof(heap_text),"%s",line);}
struct HeapCounts{unsigned long long blocks=0,bytes=0,live=0,released=0;};
bool heap_counts(HeapCounts& c){
    heap_text[0]=0;HostHeapCheck(report);
    return std::sscanf(heap_text,"memory: explicit Xbox 360 XAPI heap: %llu blocks, %llu bytes; %llu live tail errors, %llu released tail errors",
        &c.blocks,&c.bytes,&c.live,&c.released)==4;
}
bool same(const HeapCounts& a,const HeapCounts& b){
    return a.blocks==b.blocks&&a.bytes==b.bytes&&a.live==b.live&&a.released==b.released;
}
unsigned free_id(const std::array<void*,action_count>& ids,unsigned low,unsigned high){
    // Identico ordine di scansione di GetFreeActionID, ma nessuna chiamata al gioco.
    for(unsigned i=low;i<=high;i++)if(!ids[i])return i;
    return action_count;
}
struct World {
    unsigned char* payload=nullptr;
    size_t payloadBytes=0,owned=0;
    std::array<void*,action_count> ids{};
    std::vector<Node*> people;
    std::vector<void*> stage;
    Node* first=nullptr;
    Counters expected{},measured{};
    ~World(){ if(!clear())std::abort(); }
    bool clear(){
        for(auto* n:people){n->~Node();::operator delete(n);}
        people.clear();first=nullptr;
        for(auto* b:stage)if(!GameHeapRelease(b))return false;
        stage.clear();ids.fill(nullptr);
        if(payload){
            auto* old=payload;
            if(!VirtualFree(payload,0,MEM_RELEASE)||HostOwns(old))return false;
            payload=nullptr;payloadBytes=owned=0;
        }
        return true;
    }
    bool create(Profile p,unsigned seed){
        if(!clear()||p.stage>stage_capacity||p.mission>mission_capacity)return false;
        payload=static_cast<unsigned char*>(VirtualAlloc(nullptr,p.bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
        if(!payload||!HostOwns(payload))return false;
        payloadBytes=p.bytes;
        // Toccare ogni pagina: non misurare soltanto la prenotazione virtuale.
        for(size_t at=0;at<p.bytes;at+=4096)payload[at]=static_cast<unsigned char>(seed+(at>>12));
        // Copie native e figli rappresentano i derivati di stage/animazioni,
        // senza ricostruire mesh o animazioni reali.
        for(unsigned i=0;i<64;i++){
            auto* copy=static_cast<unsigned char*>(::operator new(64,std::nothrow));
            auto* child=::operator new(16,std::nothrow);
            if(!copy||!child){::operator delete(copy);::operator delete(child);return false;}
            WideOwnSized(payload+size_t(i)*4096,copy,64);
            WideOwnSized(copy+8,child,16);owned+=2;
        }
        Node* tail=nullptr;
        expected={}; measured={};
        people.reserve(p.people);
        for(unsigned i=0;i<p.people;i++){
            const bool bird=i%8==0;
            void* block=::operator new(bird?bird_bytes:walker_bytes,std::nothrow);
            if(!block)return false;
            auto* n=new(block) Node;
            n->id=i;n->kind=bird?0x21:0;n->distance=(i*17+seed)%600;
            n->flags=i%5?1:2;n->visibility=i%3;n->state=i%9;n->value=i+seed;
            if(tail)tail->next=n;else first=n;tail=n;people.push_back(n);
            expected.ticks+=n->distance<400;
            expected.nearest+=(n->distance<400)?players:0;
            expected.flee+=n->distance<=400&&!(n->flags&2)&&(n->flags&1);
            ++expected.draw;
            expected.shadow+=!(n->flags&2)&&n->visibility==2;
            expected.outline+=!(n->flags&2)&&n->visibility==2&&n->distance<=50;
        }
        stage.reserve(p.stage+p.mission);
        auto fill=[&](unsigned count,unsigned low,unsigned high){
            for(unsigned i=0;i<count;i++){
                unsigned id=free_id(ids,low,high);
                if(id==action_count)return false;
                const size_t size=stage_sizes[i%3];
                auto* b=static_cast<unsigned char*>(GameHeapAllocate(size));
                size_t checked=0;
                if(!b||!GameHeapSize(b,checked)||checked!=size)return false;
                if(reinterpret_cast<uintptr_t>(b)&15)return false;
                if(b[0]||b[size-1])return false;
                b[0]=static_cast<unsigned char>(id);b[size-1]=static_cast<unsigned char>(id>>8);
                ids[id]=b;stage.push_back(b);
            }
            return count!=high-low+1||free_id(ids,low,high)==action_count;
        };
        if(!fill(p.stage,stage_min,stage_max)||!fill(p.mission,mission_min,mission_max))return false;
        // Il primo slot liberato deve essere riutilizzabile senza uscire dal range.
        if(p.stage){
            auto* saved=ids[stage_min];ids[stage_min]=nullptr;
            if(free_id(ids,stage_min,stage_max)!=stage_min)return false;
            ids[stage_min]=saved;
        }
        expected.objects=stage.size();
        return true;
    }
    bool run(){
        for(unsigned frame=0;frame<frames;frame++){
            for(Node* n=first;n;n=n->next)if(n->distance<400){
                ++measured.ticks;
                uint32_t nearest=0xffffffff;
                for(unsigned i=0;i<players;i++){
                    // Lavoro aritmetico deterministico per quattro posizioni surrogate.
                    const uint32_t d=(n->value^(i*0x103u+frame))&0xffff;
                    if(d<nearest)nearest=d;
                    ++measured.nearest;
                }
                n->value=n->value*1664525u+nearest+1013904223u;
                measured.checksum^=n->value;
            }
            for(Node* n=first;n;n=n->next)if(n->distance<=400&&!(n->flags&2)&&(n->flags&1)){
                ++measured.flee;n->state=(n->state+1)%9;
            }
            // Tre giri di lista corrispondenti alle condizioni di DrawListDefault.
            // Sono soli conteggi CPU: nessuna draw call né collisione reale.
            for(Node* n=first;n;n=n->next)++measured.draw;
            for(Node* n=first;n;n=n->next)if(!(n->flags&2)&&n->visibility==2)++measured.shadow;
            for(Node* n=first;n;n=n->next)if(!(n->flags&2)&&n->visibility==2&&n->distance<=50)++measured.outline;
            for(auto* b:stage){
                auto* raw=static_cast<unsigned char*>(b);
                raw[1]^=static_cast<unsigned char>(frame+raw[0]);measured.checksum+=raw[1];++measured.objects;
            }
        }
        for(size_t at=0;at<payloadBytes;at+=4096)
            measured.checksum+=payload[at];
        return measured.ticks==expected.ticks*frames&&measured.nearest==expected.nearest*frames&&
               measured.flee==expected.flee*frames&&measured.draw==expected.draw*frames&&
               measured.shadow==expected.shadow*frames&&measured.outline==expected.outline*frames&&
               measured.objects==expected.objects*frames;
    }
};
struct Work {HANDLE go=nullptr;std::atomic<unsigned> done{0};unsigned seed=0;};
DWORD WINAPI worker(void* opaque){
    auto* w=static_cast<Work*>(opaque);
    if(WaitForSingleObject(w->go,10000)!=WAIT_OBJECT_0)return 1;
    std::array<void*,16> slots{};
    for(unsigned i=0;i<1024;i++){
        const unsigned k=i%slots.size();
        if(slots[k]&&!GameHeapRelease(slots[k]))return 2;
        const size_t bytes=32+((i+w->seed)%64)*16;
        slots[k]=GameHeapAllocate(bytes);
        if(!slots[k])return 3;
        static_cast<unsigned char*>(slots[k])[bytes-1]=static_cast<unsigned char>(i);
        if((i&63)==0)Sleep(0);
        ++w->done;
    }
    for(auto p:slots)if(!GameHeapRelease(p))return 4;
    return 0;
}
int failure(const char* label){std::printf("XENON_CPU_STRESS FAIL %s\n",label);return 1;}
}
int run_cpu_memory_stress_probe(){
    HeapCounts baseline{},after{};
    if(!heap_counts(baseline))return failure("heap initial report");
    const auto ownership=WideOwnershipTrackedCount();
    HANDLE gate=CreateEventA(nullptr,TRUE,FALSE,nullptr);
    Work work[2];HANDLE threads[2]{};
    if(!gate)return failure("gate");
    for(unsigned i=0;i<2;i++){
        work[i].go=gate;work[i].seed=i*31;
        threads[i]=CreateThread(nullptr,0,worker,&work[i],0,nullptr);
        if(!threads[i])std::abort();
    }
    SetEvent(gate);
    World world[2];
    bool ok=true;unsigned active=0,transitions=0;size_t peakPayload=0;
    uint64_t nearest=0,objects=0;uint32_t checksum=0;
    for(unsigned pass=0;pass<2&&ok;pass++)for(unsigned i=0;i<3&&ok;i++){
        const unsigned next=active^1;
        if(!world[next].create(profiles[i],pass*3+i+1)){ok=false;break;}
        const size_t overlap=world[active].payloadBytes+world[next].payloadBytes;
        if(overlap>peakPayload)peakPayload=overlap;
        if(WideOwnershipTrackedCount()!=ownership+world[active].owned+world[next].owned){ok=false;break;}
        if(!world[active].clear()||WideOwnershipTrackedCount()!=ownership+world[next].owned){ok=false;break;}
        active=next;++transitions;
        if(!world[active].run()){ok=false;break;}
        nearest+=world[active].measured.nearest;objects+=world[active].measured.objects;
        checksum^=world[active].measured.checksum;
    }
    for(auto& w:world)if(!w.clear())ok=false;
    for(unsigned i=0;i<2;i++){
        if(WaitForSingleObject(threads[i],10000)!=WAIT_OBJECT_0)std::abort();
        DWORD code=0;
        if(!GetExitCodeThread(threads[i],&code)||code||work[i].done.load()!=1024)ok=false;
        CloseHandle(threads[i]);
    }
    CloseHandle(gate);
    if(!ok||transitions!=6||peakPayload!=24*mib||nearest!=215616||objects!=279648||checksum!=0x244a9798||
       WideOwnershipTrackedCount()!=ownership||
       !heap_counts(after)||!same(baseline,after))return failure("lifecycle, bounds or allocator balance");
    std::printf("XENON_CPU_STRESS PASS: %u transitions, %u frames, %llu nearest candidates, %llu object visits, %zu MiB overlapping VM, 2048 concurrent heap ops, checksum=%08x; no timings\n",
       transitions,transitions*frames,static_cast<unsigned long long>(nearest),static_cast<unsigned long long>(objects),peakPayload/mib,checksum);
    return 0;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_cpu_memory_stress_probe();}
#endif
