#include <xsdk/kernel.h>
#include <cassert>
extern "C" NTSTATUS NtQueryVirtualMemory(uint32_t address, MEMORY_BASIC_INFORMATION* info, uint32_t zero) {
    assert(!zero);
    switch (address & ~uint32_t{4095}) {
    case 0x10000: *info={0x10000,0x10000,4,0x1000,0x1000,0x1002,0x20000}; return 0;
    case 0x11000: *info={0x11000,0x10000,4,0x2000,0x1000,4,0x20000}; return 0;
    case 0x12000: *info={0x11000,0x10000,4,0x2000,0x1000,4,0x20000}; return 0;
    case 0x13000: *info={0x13000,0x10000,4,0x1000,0x2000,0,0x20000}; return 0;
    case 0x14000: *info={0x14000,0,0,0x1000,0x10000,1,0}; return 0;
    case 0x15000: *info={0x15000,0x15000,4,0x1000,0x1000,0x104,0x20000}; return 0;
    case 0x16000: *info={0x16000,0x16000,4,0,0x1000,4,0x20000}; return 0;
    case 0x17000: *info={0x18000,0x17000,4,0x1000,0x1000,4,0x20000}; return 0;
    case 0xfffff000: *info={0xfffff000,0xfffff000,4,0x1000,0x1000,4,0x20000}; return 0;
    default: return STATUS_INVALID_PARAMETER;
    }
}
extern "C" uint32_t MmQueryAddressProtect(uint32_t address) {
    return address >= 0x82000000 && address < 0x82002000 ? 0x20 : 0;
}
extern "C" uint8_t MmIsAddressValid(const void* ptr) {
    auto address = reinterpret_cast<uintptr_t>(ptr);
    return address >= 0x82000000 && address < 0x82001000;
}
