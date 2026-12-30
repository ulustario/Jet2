#include <windows.h>
#include <cstdio>
#include <cstdint>

int run_memory_services_probe() {
    const auto fail = [](const char* description) { std::printf("XENON_MEMSERV FAIL: %s\n",description); return 1; };
    SYSTEM_INFO sys{};
    GetSystemInfo(&sys);
    if (sys.dwPageSize!=4096 || sys.dwAllocationGranularity!=65536 || sys.dwNumberOfProcessors!=6) return fail("system info");
    auto* p = static_cast<unsigned char*>(VirtualAlloc(nullptr,65536,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if (!p) return fail("allocation");
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(p+17,&info,sizeof(info)) || info.State!=MEM_COMMIT || IsBadReadPtr(p,8192))
        return fail("query committed");
    DWORD old=0;
    if (!VirtualProtect(p,4096,PAGE_NOACCESS,&old) || !IsBadReadPtr(p,1) || IsBadReadPtr(p+4096,1)) return fail("query protection");
    if (!VirtualProtect(p,4096,PAGE_READWRITE,&old) || IsBadReadPtr(p,1)) return fail("query restored");
    if (!VirtualFree(p+4096,4096,MEM_DECOMMIT) || !IsBadReadPtr(p+4096,1) || !VirtualQuery(p+4096,&info,sizeof(info)) ||
        info.State!=MEM_RESERVE) return fail("query decommitted");
    if (!VirtualFree(p,0,MEM_RELEASE) || !IsBadReadPtr(p,1)) return fail("query released");
    auto heap=GetProcessHeap();
    auto* block=static_cast<unsigned char*>(KernelHeapAlloc(heap,HEAP_ZERO_MEMORY,33));
    if (!block || (reinterpret_cast<uintptr_t>(block)&15)) return fail("heap allocation");
    for(unsigned i=0;i<33;i++) if(block[i]) return fail("heap zero");
    if(!KernelHeapFree(heap,0,block)) return fail("heap release");
    std::puts("XENON_MEMSERV PASS: VirtualQuery, IsBadReadPtr, protection, process heap, system info");
    return 0;
}
#ifndef JET2_INTEGRATED_PROBE
void WideBlockFreed(void*,std::size_t) {}
int main() { return run_memory_services_probe(); }
#endif
