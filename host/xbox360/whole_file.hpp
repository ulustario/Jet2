#pragma once
#include <windows.h>
namespace jet2::xbox360 {
// La coppia HostDiscFileWhole/HostDiscFileFree usa la memoria virtuale sul target,
// così WideBlockFreed conosce il lifetime anche senza sostituire malloc/free.
inline void* ReadWholeOwned(HANDLE file,DWORD bytes) {
    if(!bytes||bytes==INVALID_FILE_SIZE)return nullptr;
    void* block=VirtualAlloc(nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!block)return nullptr;
    DWORD done=0;
    if(!ReadFile(file,block,bytes,&done,nullptr)||done!=bytes) {
        VirtualFree(block,0,MEM_RELEASE);
        return nullptr;
    }
    return block;
}
inline void ReleaseWholeOwned(void* block) {
    if(block)(void)VirtualFree(block,0,MEM_RELEASE);
}
}
