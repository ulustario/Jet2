#include "memory_query_native.hpp"
#include <xsdk/kernel.h>

namespace jet2::xbox360 {
bool query_native_memory(std::uint32_t address, NativeMemoryRegion& region) noexcept {
    MEMORY_BASIC_INFORMATION info{};
    const auto status = NtQueryVirtualMemory(address, &info, 0);
    if (NT_SUCCESS(status)) {
        region = {info.base_address, info.allocation_base, info.allocation_protect,
                  info.region_size, info.state, info.protect, info.type};
        return true;
    }
    // Su hardware le pagine dell'immagine rifiutano NtQueryVirtualMemory. Non inventare
    // dimensione o base dell'immagine: si conosce solo la pagina e sua protezione.
    if (status != STATUS_INVALID_PARAMETER) return false;
    const auto protection = MmQueryAddressProtect(address);
    if (!protection || !MmIsAddressValid(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(address))))
        return false;
    const auto page = address & ~std::uint32_t{4095};
    region = {page, 0, 0, 4096, MEM_COMMIT, protection, 0};
    return true;
}
}
