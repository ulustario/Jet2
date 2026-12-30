// Regressione dell'ordine di init PPC32: vera VirtualAlloc prima di main.
// 380 byte, commit+reserve, PAGE_READWRITE come il primo crash osservato.
#include "../../../../host/xbox360/memory_abi.hpp"
#include <cstdio>
namespace {
constinit unsigned char* early=nullptr;
struct Preinit {
    Preinit() {
        early=static_cast<unsigned char*>(KernelVirtualAlloc(nullptr,380,0x3000,4));
        if(early){early[0]=0x4a;early[379]=0xb7;}
    }
};
__attribute__((init_priority(101))) Preinit preinit;
}
int run_preinit_memory_probe(){
    // Il blocco deve sopravvivere a tutti i restanti costruttori globali.
    // Verifica ownership e dati, non solo il fatto che l'alloc non sia crashata.
    if(!early||!HostOwns(early)||HostVirtualRunBytes(early)!=0x10000||
       !HostVirtualReadable(early,380)||early[0]!=0x4a||early[379]!=0xb7)return 1;
    auto* p=early;early=nullptr;
    if(!KernelVirtualFree(p,0,0x8000)||HostOwns(p))return 2;
    std::puts("XENON_PREINIT_MEMORY PASS: global ctor alloc 380 bytes before main, registry survives init, exact release");
    return 0;
}
