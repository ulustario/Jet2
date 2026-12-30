#pragma once
#include "../../../host/xbox360/game_heap.hpp"
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cstdio>
extern "C" void HostHeapCheck(void(*put)(const char*));

namespace jet2::xbox360::test {
inline void* nested{};
inline unsigned callbacks=0;
inline bool callback_ok=true;
inline bool saw_report=false;
inline void on_free(void* p,std::size_t bytes) {
    ++callbacks;
    std::size_t ignored=0;
    if(GameHeapSize(p,ignored)||GameHeapRelease(p))callback_ok=false;
    if(bytes==47 && nested) {
        auto* next=nested; nested=nullptr;
        if(!GameHeapRelease(next))callback_ok=false;
    }
}
inline void report(const char* line){saw_report=std::strstr(line,"0 blocks, 0 bytes")!=nullptr;}
inline int check_heap() {
    callbacks=0;
    callback_ok=true;
    nested=nullptr;
    saw_report=false;
    void* foreign=std::malloc(9);
    std::size_t bytes=0;
    if(!foreign||GameHeapRelease(foreign)||GameHeapSize(foreign,bytes))return 1;
    std::free(foreign);
    for(std::size_t n=0;n<65;n++) {
        auto* p=static_cast<unsigned char*>(GameHeapAllocate(n));
        if(!p||(reinterpret_cast<std::uintptr_t>(p)&15)||!GameHeapSize(p,bytes)||bytes!=n)return 2;
        for(std::size_t i=0;i<n;i++)if(p[i])return 3;
        if(n && (GameHeapSize(p+1,bytes)||GameHeapRelease(p+1)))return 4;
        std::memset(p,0xb7,n);
        if(!GameHeapRelease(p))return 5;
    }
    auto* a=GameHeapAllocate(47);
    nested=GameHeapAllocate(12);
    if(!a||!nested||!GameHeapRelease(a)||nested||!callback_ok||callbacks!=67)return 6;
    if(GameHeapAllocate(0x7fffffff))return 7;
    // Verifica canary intenzionalmente dentro la capacità effettiva del test.
    auto* corrupt=static_cast<unsigned char*>(GameHeapAllocate(10));
    if(!corrupt)return 8;
    corrupt[10]=0;
    if(!GameHeapRelease(corrupt))return 9;
    HostHeapCheck(report);
    if(!saw_report)return 10;
    return 0;
}
}
