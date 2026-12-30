#include "game_heap.hpp"
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <new>
#include <pthread.h>

void WideBlockFreed(void* block,std::size_t bytes);
// Esportato anche da CRT desktop. Sul target non modifica il comportamento di new/malloc.
thread_local bool g_systemHeap;

namespace jet2::xbox360 {
namespace {
constexpr unsigned bucket_count=1024;
constexpr unsigned char tail[]={0x4a,0x65,0x74,0x32,0xe7,0x1d,0xb1,0x0c};
struct Entry {
    Entry* next;
    void* block;
    std::size_t bytes;
    bool releasing;
};
Entry* buckets[bucket_count]{};
pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
unsigned long long corrupt_released=0;
struct Lock {
    Lock(){ if(pthread_mutex_lock(&mutex)!=0) std::abort(); }
    ~Lock(){ if(pthread_mutex_unlock(&mutex)!=0) std::abort(); }
};
unsigned Index(const void* block) {
    auto key=reinterpret_cast<std::uintptr_t>(block)>>4;
    return (key^(key>>10)^(key>>20))&(bucket_count-1);
}
Entry** Find(const void* block) {
    auto** link=&buckets[Index(block)];
    while(*link && (*link)->block!=block) link=&(*link)->next;
    return link;
}
bool Whole(const Entry& entry) {
    return std::memcmp(static_cast<const unsigned char*>(entry.block)+entry.bytes,tail,sizeof(tail))==0;
}
}
void* GameHeapAllocate(std::size_t bytes) {
    if(bytes>0x7fff0000) return nullptr; // stesso limite del CRT Jet2
    auto* entry=static_cast<Entry*>(std::malloc(sizeof(Entry)));
    if(!entry) return nullptr;
    auto* block=static_cast<unsigned char*>(std::calloc(1,bytes+sizeof(tail)));
    if(!block||(reinterpret_cast<std::uintptr_t>(block)&15)) {
        std::free(block);std::free(entry);return nullptr;
    }
    std::memcpy(block+bytes,tail,sizeof(tail));
    // Metadata separati: evitare di dereferenziare header arbitrari per puntatori esterni.
    { Lock lock; const auto i=Index(block); new (entry) Entry{buckets[i],block,bytes,false}; buckets[i]=entry; }
    return block;
}
bool GameHeapSize(const void* block,std::size_t& bytes) {
    Lock lock;
    auto* entry=*Find(block);
    if(!entry||entry->releasing) return false;
    bytes=entry->bytes;return true;
}
bool GameHeapRelease(void* block) {
    if(!block) return true;
    Entry* entry=nullptr;
    {
        Lock lock;
        entry=*Find(block);
        if(!entry||entry->releasing) return false;
        entry->releasing=true;
    }
    // La callback può liberare altri blocchi del gioco. Non tenere il mutex.
    // I free duplicati o reentranti dello stesso blocco sono rifiutati.
    WideBlockFreed(block,entry->bytes);
    {
        Lock lock;
        if(!Whole(*entry)) ++corrupt_released;
        auto** link=Find(block);
        if(*link!=entry) std::abort();
        *link=entry->next;
    }
    std::free(block);
    std::free(entry);
    return true; // il blocco è effettivamente rilasciato; corruzione registrata a parte
}
void ReportGameHeap(void (*put)(const char*)) {
    if(!put) return;
    if(pthread_mutex_trylock(&mutex)!=0) {
        put("memory: explicit Xbox 360 XAPI heap, report unavailable (lock busy)");
        return;
    }
    unsigned long long bytes=0,blocks=0,broken=0,retired=corrupt_released;
    for(auto* bucket:buckets) for(auto* e=bucket;e;e=e->next) {
        ++blocks; bytes+=e->bytes;
        // I blocchi in rilascio sono ancora allocati ma in uso dalla callback; non ispezionarli.
        if(!e->releasing && !Whole(*e)) ++broken;
    }
    if(pthread_mutex_unlock(&mutex)!=0)std::abort();
    char line[200];
    std::snprintf(line,sizeof(line),"memory: explicit Xbox 360 XAPI heap: %llu blocks, %llu bytes; %llu live tail errors, %llu released tail errors (native CRT excluded)",
                  blocks,bytes,broken,retired);
    put(line);
}
}
extern "C" void HostHeapCheck(void(*put)(const char*)) { jet2::xbox360::ReportGameHeap(put); }
