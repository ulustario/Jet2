// Test host only: raw memory service substituted, filesystem and kernel real.
#include <windows.h>
#include <cassert>
#include <cstdlib>
extern "C" const char* const ExLoadedCommandLine="\"default.xex\"";
extern "C" void* KernelVirtualAlloc(void*,SIZE_T bytes,DWORD type,DWORD protect){
    assert(type==(MEM_COMMIT|MEM_RESERVE)&&protect==PAGE_READWRITE);
    return std::calloc(1,bytes);
}
extern "C" BOOL KernelVirtualFree(void* block,SIZE_T length,DWORD type) {
    assert(!length&&type==MEM_RELEASE);std::free(block);return TRUE;
}
