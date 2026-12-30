#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <new>
#include <cstring>
#include "../../../../host/xbox360/game_heap.hpp"
#undef VirtualAlloc
#undef VirtualFree
extern "C" void* VirtualAlloc(void*,size_t,DWORD,DWORD);
extern "C" BOOL VirtualFree(void*,size_t,DWORD);
extern "C" void* GlobalAlloc(unsigned,size_t);
extern "C" void* LocalFree(void*);
extern "C" bool HostOwns(const void*);
void WideOwn(const void*,void*);
void WideOwnSized(const void*,void*,size_t);
std::size_t WideOwnershipTrackedCount();
int run_preinit_memory_probe();
int run_filesystem_probe();
int run_storage_probe();
int run_save_codec_probe();
int run_diagnostics_probe();
int run_thread_reap_probe();
int run_file_descriptor_probe();
namespace {
const unsigned char static_bytes[16]={1,2,3};
int integer_alias() {
    static_assert(sizeof(LARGE_INTEGER)==8 && sizeof(ULARGE_INTEGER)==8);
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    static_assert(offsetof(LARGE_INTEGER,HighPart)==0 && offsetof(LARGE_INTEGER,LowPart)==4);
    static_assert(offsetof(ULARGE_INTEGER,HighPart)==0 && offsetof(ULARGE_INTEGER,LowPart)==4);
#else
    static_assert(offsetof(LARGE_INTEGER,LowPart)==0 && offsetof(LARGE_INTEGER,HighPart)==4);
#endif
    LARGE_INTEGER s{};
    s.QuadPart=0x1122334455667788LL;
    if(s.HighPart!=0x11223344||s.LowPart!=0x55667788||s.u.HighPart!=0x11223344||s.u.LowPart!=0x55667788)return 1;
    s.u.HighPart=-1;s.u.LowPart=0xabcdef01;
    if(s.QuadPart!=(-4294967296LL+0xabcdef01LL))return 2;
    ULARGE_INTEGER u{};
    u.QuadPart=0xfedcba9876543210ULL;
    if(u.HighPart!=0xfedcba98||u.LowPart!=0x76543210||u.u.HighPart!=0xfedcba98||u.u.LowPart!=0x76543210)return 3;
    u.u.HighPart=0x12345678;u.u.LowPart=0xabcdef01;
    if(u.QuadPart!=0x12345678abcdef01ULL)return 4;
    std::puts("XENON_INTABI PASS: native signed/unsigned QuadPart aliases HighPart/LowPart");
    return 0;
}
int ownership_and_memory(){
    auto* p=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!p||!HostOwns(p)||IsBadReadPtr(p,4096))return 1;
    auto* nested=static_cast<unsigned char*>(::operator new(32,std::nothrow));
    auto* leaf=::operator new(12,std::nothrow);
    if(!nested||!leaf)return 2;
    const auto before=WideOwnershipTrackedCount();
    WideOwnSized(p+7,nested,32);
    WideOwn(nested+5,leaf);
    if(WideOwnershipTrackedCount()!=before+2)return 3;
    if(!VirtualFree(p,0,MEM_RELEASE)||HostOwns(p)||WideOwnershipTrackedCount()!=before)return 4;
    auto* heap=static_cast<unsigned char*>(GlobalAlloc(0x40,37));
    std::size_t bytes=0;
    if(!heap||(reinterpret_cast<std::uintptr_t>(heap)&15)||!jet2::xbox360::GameHeapSize(heap,bytes)||bytes!=37)return 5;
    for(unsigned i=0;i<37;i++)if(heap[i])return 6;
    auto* child=::operator new(8,std::nothrow);
    if(!child)return 7;
    WideOwn(heap+1,child);
    if(WideOwnershipTrackedCount()!=before+1||LocalFree(heap)||WideOwnershipTrackedCount()!=before)return 8;
    auto* native=std::malloc(8);
    if(!native||LocalFree(native)!=native)return 9;
    std::free(native);
#ifndef JET2_NATIVE_SERVICES_HOST_AUDIT
    // DrawUP e shader declaration: verificare anche stack/static/CRT nativi,
    // senza considerare ogni indirizzo leggibile. LP64 non simula questi indirizzi.
    unsigned char stack[64]{};
    auto* crt=std::malloc(64);
    if(!crt)return 10;
    const bool static_ok=!IsBadReadPtr(static_bytes,sizeof(static_bytes));
    const bool stack_ok=!IsBadReadPtr(stack,sizeof(stack));
    const bool crt_ok=!IsBadReadPtr(crt,64);
    std::printf("native readable ranges: image=%d stack=%d CRT=%d\n",int(static_ok),int(stack_ok),int(crt_ok));
    std::free(crt);
    if(!static_ok||!stack_ok||!crt_ok)return 10;
    if(!IsBadReadPtr(nullptr,1))return 11;
#endif
    std::puts("XENON_NATIVE_OWNERSHIP PASS: real Virtual/GlobalAlloc, real WideOwn nested release, explicit CRT boundary");
    return 0;
}
}
int main(){
    if(const int r=run_preinit_memory_probe()){std::printf("XENON_PREINIT_MEMORY FAIL %d\n",r);return r;}
    const int alias=integer_alias();
    if(alias){std::printf("XENON_INTABI FAIL %d\n",alias);return alias;}
    const int ownership=ownership_and_memory();
    if(ownership){std::printf("XENON_NATIVE_OWNERSHIP FAIL %d\n",ownership);return ownership;}
    if(const int r=run_diagnostics_probe())return 20+r;
    if(const int r=run_filesystem_probe())return 40+r;
    if(const int r=run_save_codec_probe())return 60+r;
    if(const int r=run_storage_probe())return 100+r;
    if(const int r=run_thread_reap_probe())return 140+r;
    if(const int r=run_file_descriptor_probe())return 160+r;
    std::puts("XENON_NATIVE_SERVICES PASS: linked real archive (memory, ownership, runtime, storage, saves, diagnostics)");
    return 0;
}
