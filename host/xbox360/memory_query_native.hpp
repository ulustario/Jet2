#pragma once
#include <cstdint>

namespace jet2::xbox360 {
// Non includere insieme gli header Windows Jet2 e xsdk: entrambi definiscono MEMORY_BASIC_INFORMATION.
struct NativeMemoryRegion {
    std::uint32_t base, allocation, allocation_protection, size, state, protection, type;
};
bool query_native_memory(std::uint32_t address, NativeMemoryRegion& region) noexcept;
}
