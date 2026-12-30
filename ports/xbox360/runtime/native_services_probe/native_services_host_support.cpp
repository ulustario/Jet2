// HOST AUDIT ONLY: native Linux mmap backs raw NT virtual calls. The entire
// Jet2 native archive including WideBlockFreed, kernel and logger is real.
// This TU is forbidden on the PPC target.
#ifndef JET2_NATIVE_SERVICES_HOST_AUDIT
#error Only host audit may build the raw SDK simulation
#endif
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <sys/mman.h>
#include <map>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cassert>
#include <cstdarg>
#include <mutex>

namespace {
constexpr NTSTATUS bad=STATUS_INVALID_PARAMETER;
struct Region { std::uint32_t bytes; std::vector<std::uint32_t> protection; };
// Il mock NT puo' essere raggiunto da un costruttore globale prima di main.
// Non introdurre nel solo test la stessa dipendenza di ordine che verifichiamo.
struct Registry {
    std::map<std::uintptr_t,Region> regions;
    std::mutex lock;
};
Registry& registry(){static Registry value;return value;}
int linux_protection(std::uint32_t p) {
    return p==PAGE_READWRITE?PROT_READ|PROT_WRITE:p==PAGE_READONLY?PROT_READ:PROT_NONE;
}
auto find(std::uintptr_t address) {
    auto it=registry().regions.upper_bound(address);
    if(it==registry().regions.begin())return registry().regions.end();
    --it;
    return address-it->first<it->second.bytes?it:registry().regions.end();
}
bool protect_range(std::uintptr_t address,std::uint32_t bytes,std::uint32_t native,bool committed) {
    auto it=find(address);
    if(it==registry().regions.end()||bytes>it->second.bytes-(address-it->first))return false;
    if(mprotect(reinterpret_cast<void*>(address),bytes,linux_protection(native)))return false;
    const auto at=(address-it->first)/4096;
    for(std::size_t n=0;n<bytes/4096;n++)it->second.protection[at+n]=committed?native:0;
    return true;
}
}
extern "C" const char* const ExLoadedCommandLine="\"default.xex\"";
extern "C" void xsdk_log_write(const char* fmt,...) {
    va_list args;va_start(args,fmt);std::vprintf(fmt,args);va_end(args);std::puts("");
}
extern "C" const char* xsdk_log_path(){return nullptr;}
extern "C" NTSTATUS NtAllocateVirtualMemory(void** base,std::uint32_t* bytes,std::uint32_t type,std::uint32_t protection,std::uint32_t) {
    std::lock_guard<std::mutex> guard(registry().lock);
    if(type==MEM_RESERVE) {
        const auto raw=mmap(nullptr,*bytes+0x10000,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_32BIT,-1,0);
        if(raw==MAP_FAILED)return bad;
        const auto original=reinterpret_cast<std::uintptr_t>(raw),aligned=(original+0xffff)&~std::uintptr_t(0xffff);
        const auto prefix=aligned-original,suffix=0x10000-prefix;
        if(prefix&&munmap(raw,prefix))return bad;
        if(suffix&&munmap(reinterpret_cast<void*>(aligned+*bytes),suffix))return bad;
        *base=reinterpret_cast<void*>(aligned);
        return registry().regions.emplace(aligned,Region{*bytes,std::vector<std::uint32_t>(*bytes/4096,0)}).second?0:bad;
    }
    if(type==MEM_COMMIT)return protect_range(reinterpret_cast<std::uintptr_t>(*base),*bytes,protection,true)?0:bad;
    return bad;
}
extern "C" NTSTATUS NtFreeVirtualMemory(void** base,std::uint32_t* bytes,std::uint32_t type,std::uint32_t) {
    std::lock_guard<std::mutex> guard(registry().lock);
    const auto address=reinterpret_cast<std::uintptr_t>(*base);
    if(type==MEM_RELEASE&&!*bytes) {
        auto it=registry().regions.find(address);
        if(it==registry().regions.end()||munmap(*base,it->second.bytes))return bad;
        registry().regions.erase(it);return 0;
    }
    if(type==MEM_DECOMMIT)return protect_range(address,*bytes,PAGE_NOACCESS,false)&&!madvise(*base,*bytes,MADV_DONTNEED)?0:bad;
    return bad;
}
extern "C" NTSTATUS NtProtectVirtualMemory(void** base,std::uint32_t* bytes,std::uint32_t protect,std::uint32_t* old,std::uint32_t) {
    std::lock_guard<std::mutex> guard(registry().lock);
    const auto address=reinterpret_cast<std::uintptr_t>(*base);
    auto it=find(address);if(it==registry().regions.end())return bad;
    *old=it->second.protection[(address-it->first)/4096];
    return protect_range(address,*bytes,protect,true)?0:bad;
}
extern "C" NTSTATUS NtQueryVirtualMemory(std::uint32_t address,MEMORY_BASIC_INFORMATION* info,std::uint32_t zero) {
    std::lock_guard<std::mutex> guard(registry().lock);
    if(zero||!info)return bad;
    const std::uint32_t page=address&~std::uint32_t{4095};
    auto it=find(page);
    if(it==registry().regions.end()){*info={page,0,0,4096,0x10000,PAGE_NOACCESS,0};return 0;}
    const auto index=(page-it->first)/4096;
    const auto protect=it->second.protection[index];
    auto first=index,end=index+1;
    while(first&&it->second.protection[first-1]==protect)--first;
    while(end<it->second.protection.size()&&it->second.protection[end]==protect)++end;
    *info={std::uint32_t(it->first+first*4096),std::uint32_t(it->first),PAGE_READWRITE,
        std::uint32_t((end-first)*4096),protect?MEM_COMMIT:MEM_RESERVE,protect,0x20000};
    return 0;
}
extern "C" std::uint32_t MmQueryAddressProtect(std::uint32_t){return 0;}
extern "C" std::uint8_t MmIsAddressValid(const void*){return 0;}
