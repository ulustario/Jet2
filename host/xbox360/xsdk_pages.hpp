#pragma once
#include "page_runs.hpp"
#include <sys/mman.h>

namespace jet2::xbox360 {

// Adapter reale per xsdk/newlib. Usa esclusivamente mapping anonimi e munmap parziale,
// non MAP_FIXED né API GPU (la memoria grafica segue un percorso differente).
struct XsdkPageProvider {
    std::uint32_t allocate(std::uint32_t bytes) const noexcept {
        const auto alignment = PageRuns32::piece;
        if (!bytes || (bytes & (alignment - 1)) || bytes > UINT32_MAX - alignment) return 0;
        const auto total = bytes + alignment;
        void* raw = mmap(nullptr, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (raw == MAP_FAILED) return 0;
        const auto address = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(raw));
        // xsdk usa aritmetica a 32 bit per la fine dell'intervallo in munmap.
        if (!address || address > UINT32_MAX || total > UINT32_MAX - address) {
            (void)munmap(raw, total);
            return 0;
        }
        const auto base = (address + alignment - 1) & ~std::uint64_t(alignment - 1);
        const auto prefix = static_cast<std::uint32_t>(base - address);
        const auto suffix = total - prefix - bytes;
        if ((prefix && munmap(raw, prefix) != 0) ||
            (suffix && munmap(reinterpret_cast<void*>(static_cast<std::uintptr_t>(base + bytes)), suffix) != 0)) {
            // Le parti già decommitted sono valide per munmap xsdk (GUIDE.md), evitando perdita del run.
            (void)munmap(raw, total);
            return 0;
        }
        return static_cast<std::uint32_t>(base);
    }
    bool release(std::uint32_t base, std::uint32_t bytes) const noexcept {
        return munmap(reinterpret_cast<void*>(static_cast<std::uintptr_t>(base)), bytes) == 0;
    }
};
} // namespace jet2::xbox360
