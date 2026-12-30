#pragma once
#include <cstddef>
#include <cstdint>
namespace jet2::xbox360::file_read {
// Buffer nativi: KernelReadFile limita una singola richiesta a ssize_t PPC32.
inline bool size(uint32_t low,uint32_t high,uint32_t& result) {
    if(high || !low || low>0x7fffffffu) return false;
    result=low;return true;
}
inline bool complete(uint32_t requested,uintptr_t status,uintptr_t bytes) {
    return requested!=0 && status==0 && bytes==requested;
}
}
