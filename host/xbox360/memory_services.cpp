// Servizi di memoria del layer Win32 Jet2; selezionare insieme a memory_abi.cpp,
// ma senza host/posix/memory.cpp né --wrap=malloc/free di host/crt.cpp.
#include <windows.h>
#include "memory_query_native.hpp"
#include <cstdlib>
#include <unistd.h>

namespace {
using jet2::xbox360::NativeMemoryRegion;
constexpr std::uint64_t address_limit = std::uint64_t{1} << 32;
constexpr std::uint32_t page_size = 4096;
constexpr std::uint32_t allocation_granularity = 65536;
bool Query(const void* address, NativeMemoryRegion& region) noexcept {
    const auto value = reinterpret_cast<std::uintptr_t>(address);
    if (std::uint64_t{value} >= address_limit ||
        !jet2::xbox360::query_native_memory(static_cast<std::uint32_t>(value), region)) return false;
    const auto end = std::uint64_t{region.base} + region.size;
    return region.size && !(region.base % page_size) && !(region.size % page_size) &&
           region.base <= value && end > value && end <= address_limit &&
           (region.state == MEM_COMMIT || region.state == MEM_RESERVE || region.state == MEM_FREE);
}
bool Readable(const NativeMemoryRegion& region) noexcept {
    if (region.state != MEM_COMMIT || (region.protection & 0x100)) return false; // PAGE_GUARD
    // Il kernel Xbox 360 può restituire bit aggiuntivi (0x1000 su pagina sola lettura).
    switch (region.protection & 0xff) {
    case PAGE_READONLY: case PAGE_READWRITE: case 0x08: // WRITECOPY
    case 0x20: case PAGE_EXECUTE_READWRITE: case 0x80: return true;
    default: return false;
    }
}
// Il sentinel del process heap di Jet2 non è un HANDLE NT.
void* ProcessHeap() noexcept { return reinterpret_cast<void*>(std::uintptr_t{1}); }
bool ValidHeap(void* heap) noexcept { return !heap || heap == ProcessHeap(); }
}

extern "C" SIZE_T VirtualQuery(const void* address, MEMORY_BASIC_INFORMATION* information, SIZE_T size) {
    NativeMemoryRegion region{};
    if (!information || size < sizeof(*information) || !Query(address, region)) return 0;
    *information = {};
    information->BaseAddress = reinterpret_cast<void*>(static_cast<std::uintptr_t>(region.base));
    information->AllocationBase = reinterpret_cast<void*>(static_cast<std::uintptr_t>(region.allocation));
    information->AllocationProtect = region.allocation_protection;
    information->RegionSize = region.size;
    information->State = region.state;
    information->Protect = region.protection;
    information->Type = region.type;
    return sizeof(*information);
}

extern "C" BOOL IsBadReadPtr(const void* address, UINT_PTR bytes) {
    if (!bytes) return FALSE;
    auto cursor = std::uint64_t{reinterpret_cast<std::uintptr_t>(address)};
    if (!cursor || cursor >= address_limit || bytes > address_limit - cursor) return TRUE;
    const auto end = cursor + bytes;
    do {
        NativeMemoryRegion region{};
        if (!Query(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(cursor)), region) || !Readable(region))
            return TRUE;
        cursor = std::uint64_t{region.base} + region.size;
    } while (cursor < end);
    return FALSE;
}

extern "C" HANDLE GetProcessHeap(void) { return ProcessHeap(); }
extern "C" void* KernelHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    // Allineamento 16 byte garantito da newlib/xsdk. Mantiene l'allocazione azzerata di Jet2,
    // usata anche quando HEAP_ZERO_MEMORY non è esplicitato. Nessuna sostituzione del CRT.
    if (!ValidHeap(heap) || (flags & ~static_cast<DWORD>(HEAP_ZERO_MEMORY))) return nullptr;
#if UINTPTR_MAX > UINT32_MAX
    if (bytes > UINT32_MAX) return nullptr;
#endif
    return std::calloc(1, bytes ? bytes : 1);
}
extern "C" BOOL KernelHeapFree(HANDLE heap, DWORD flags, void* block) {
    if (!ValidHeap(heap) || flags) return FALSE;
    // Come sul PC, il chiamante deve passare un pointer valido dello stesso heap.
    std::free(block);
    return TRUE;
}
extern "C" BOOL HeapDestroy(HANDLE) {
    // Non esistono heap privati nel subset: non distruggere l'heap globale del CRT.
    return FALSE;
}

extern "C" void GetSystemInfo(SYSTEM_INFO* information) {
    if (!information) return;
    *information = {};
    information->dwPageSize = page_size;
    information->dwAllocationGranularity = allocation_granularity;
    const auto online = sysconf(_SC_NPROCESSORS_ONLN);
    // xsdk restituisce 6; non promette scheduling automatico su tutti i thread HW.
    information->dwNumberOfProcessors = online >= 1 && online <= 32 ? static_cast<DWORD>(online) : 1;
    information->dwActiveProcessorMask = (std::uint64_t{1} << information->dwNumberOfProcessors) - 1;
}
