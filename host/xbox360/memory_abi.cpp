// Implementazione nativa per il subset VirtualAlloc/Free/Protect di Jet2.
// Non usare insieme a host/posix/memory.cpp. Non include windows.h: xsdk dichiara tipi omonimi.
#include "memory_abi.hpp"
#include "virtual_memory.hpp"
#include <xsdk/kernel.h>
#include <pthread.h>
#include <cstdlib>

void WideBlockFreed(void* block, std::size_t size); // WideFiles.cpp
namespace {
using namespace jet2::xbox360;
void* ptr(std::uint32_t address) noexcept {
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(address));
}
bool addr32(const void* p, std::uint32_t& address) noexcept {
    const auto value = reinterpret_cast<std::uintptr_t>(p);
#if UINTPTR_MAX > UINT32_MAX
    if (value > UINT32_MAX) return false;
#endif
    address = static_cast<std::uint32_t>(value);
    return true;
}
struct PthreadLock {
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    void lock() noexcept { if (pthread_mutex_lock(&mutex) != 0) std::abort(); }
    void unlock() noexcept { if (pthread_mutex_unlock(&mutex) != 0) std::abort(); }
};
struct RawKernelProvider {
    std::uint32_t reserve(std::uint32_t bytes, std::uint32_t protection) const noexcept {
        void* base = nullptr;
        auto size = bytes;
        if (!NT_SUCCESS(NtAllocateVirtualMemory(&base, &size, MEM_RESERVE, protection, 0))) return 0;
        std::uint32_t address = 0;
        if (!addr32(base, address) || !address || (address & (PageRuns32::piece - 1))
            || size != bytes || bytes > UINT32_MAX - address) {
            size = 0;
            (void)NtFreeVirtualMemory(&base, &size, MEM_RELEASE, 0);
            return 0;
        }
        return address;
    }
    bool commit(std::uint32_t address, std::uint32_t bytes, std::uint32_t protection) const noexcept {
        void* base = ptr(address); auto size = bytes;
        return NT_SUCCESS(NtAllocateVirtualMemory(&base, &size, MEM_COMMIT, protection, 0));
    }
    bool decommit(std::uint32_t address, std::uint32_t bytes) const noexcept {
        void* base = ptr(address); auto size = bytes;
        return NT_SUCCESS(NtFreeVirtualMemory(&base, &size, MEM_DECOMMIT, 0));
    }
    bool release(std::uint32_t address, std::uint32_t) const noexcept {
        void* base = ptr(address); std::uint32_t size = 0;
        return NT_SUCCESS(NtFreeVirtualMemory(&base, &size, MEM_RELEASE, 0));
    }
    bool protect(std::uint32_t address, std::uint32_t bytes, std::uint32_t protection) const noexcept {
        void* base = ptr(address); auto size = bytes; std::uint32_t old = 0;
        return NT_SUCCESS(NtProtectVirtualMemory(&base, &size, protection, &old, 0));
    }
};
// I costruttori globali del gioco possono chiamare VirtualAlloc prima di main.
// Le reference provider_/mutex_ devono esistere prima di ogni init_array.
// constinit vieta una inizializzazione dinamica futura accidentale.
constinit RawKernelProvider provider;
constinit PthreadLock memory_lock;
constinit VirtualMemory32<RawKernelProvider, PthreadLock> memory(provider, memory_lock);
}

extern "C" void* HostLowAlloc(void* address, std::size_t bytes, std::uint32_t type, std::uint32_t protection) {
    std::uint32_t value = 0;
    if (!addr32(address, value)) return nullptr;
    return ptr(memory.allocate(value, bytes, type, protection));
}
extern "C" void* KernelVirtualAlloc(void* address, std::size_t bytes, std::uint32_t type, std::uint32_t protection) {
    return HostLowAlloc(address, bytes, type, protection);
}
extern "C" int KernelVirtualFree(void* address, std::size_t bytes, std::uint32_t type) {
    std::uint32_t value = 0;
    if (!addr32(address, value)) return 0;
    return memory.free(value, bytes, type, [](std::uint32_t base, std::uint32_t run) {
        WideBlockFreed(ptr(base), run);
    }) ? 1 : 0;
}
extern "C" int VirtualProtect(void* address, std::size_t bytes, std::uint32_t protection, std::uint32_t* old) {
    std::uint32_t value = 0;
    return old && addr32(address, value) && memory.protect(value, bytes, protection, *old) ? 1 : 0;
}
extern "C" bool HostOwns(const void* address) {
    std::uint32_t value = 0;
    return addr32(address, value) && memory.owns(value);
}
extern "C" std::size_t HostVirtualRunBytes(const void* base) {
    std::uint32_t value = 0;
    return addr32(base, value) ? memory.run_bytes(value) : 0;
}
extern "C" bool HostVirtualReadable(const void* address, std::size_t bytes) {
    std::uint32_t value = 0;
    return addr32(address, value) && memory.readable(value, bytes);
}
