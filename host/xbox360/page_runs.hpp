#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace jet2::xbox360 {

// Indirizzi virtuali a 32 bit. Due bitmap da 8 KiB sostituiscono le tabelle host a 48 bit.
// La sincronizzazione rimane responsabilità del chiamante, come per i run della memoria host.
class PageRuns32 {
public:
    static constexpr std::uint32_t piece = 0x10000;
    static constexpr std::uint32_t piece_count = 0x10000;

    static bool round_size(std::uint64_t bytes, std::uint32_t& rounded) noexcept {
        if (bytes == 0 || bytes > 0xFFFF0000ULL) return false;
        rounded = static_cast<std::uint32_t>((bytes + piece - 1) & ~std::uint64_t(piece - 1));
        return true;
    }

    // Registra un intervallo reale di pagine già allocate, senza alterare la tabella in caso di collisione.
    bool claim(std::uint32_t base, std::uint32_t bytes) noexcept {
        if (base == 0 || (base & (piece - 1)) || bytes == 0 || (bytes & (piece - 1))) return false;
        const auto first = base / piece;
        const auto count = bytes / piece;
        if (count > piece_count - first) return false;
        for (auto i = first; i < first + count; ++i) if (test(taken_, i)) return false;
        for (auto i = first; i < first + count; ++i) set(taken_, i, true);
        set(first_, first, true);
        return true;
    }

    bool owns(std::uint32_t address) const noexcept {
        return test(taken_, address / piece);
    }

    // Base esatta della riserva che contiene un indirizzo, oppure zero.
    std::uint32_t base_of(std::uint32_t address) const noexcept {
        auto i = address / piece;
        if (!test(taken_, i)) return 0;
        while (i != 0 && !test(first_, i)) --i;
        return i * piece;
    }

    // I run adiacenti restano distinti; un indirizzo interno non è una base valida.
    std::uint32_t run_bytes(std::uint32_t base) const noexcept {
        if (base & (piece - 1)) return 0;
        const auto first = base / piece;
        if (!test(first_, first)) return 0;
        auto end = first + 1;
        while (end < piece_count && test(taken_, end) && !test(first_, end)) ++end;
        return (end - first) * piece;
    }

    bool forget(std::uint32_t base) noexcept {
        const auto bytes = run_bytes(base);
        if (!bytes) return false;
        const auto first = base / piece;
        const auto count = bytes / piece;
        set(first_, first, false);
        for (auto i = first; i < first + count; ++i) set(taken_, i, false);
        return true;
    }

private:
    std::uint8_t taken_[piece_count / 8]{};
    std::uint8_t first_[piece_count / 8]{};

    static bool test(const std::uint8_t* bitmap, std::uint32_t i) noexcept {
        return (bitmap[i >> 3] & (std::uint8_t(1) << (i & 7))) != 0;
    }
    static void set(std::uint8_t* bitmap, std::uint32_t i, bool on) noexcept {
        const auto mask = std::uint8_t(1) << (i & 7);
        if (on) bitmap[i >> 3] |= mask;
        else bitmap[i >> 3] &= static_cast<std::uint8_t>(~mask);
    }
};
static_assert(sizeof(PageRuns32) == 16384, "Le bitmap devono occupare soltanto 16 KiB");

// Il provider restituisce una mappatura nuova, allineata a 64 KiB, oppure 0.
// release() restituisce true solo dopo il rilascio effettivo. Il chiamante serializza le operazioni;
// i risultati false consentono di conservare la proprietà del run se il kernel rifiuta il rilascio.
template<class Provider>
class PageArena32 {
public:
    explicit PageArena32(Provider& provider) noexcept : provider_(provider) {}
    PageArena32(const PageArena32&) = delete;
    PageArena32& operator=(const PageArena32&) = delete;

    std::uint32_t take(std::uint64_t bytes) {
        std::uint32_t rounded = 0;
        if (!PageRuns32::round_size(bytes, rounded)) return 0;
        const auto base = provider_.allocate(rounded);
        if (!base) return 0;
        // L'assenza di collisioni è un requisito del provider, non un modo di riciclare un run esistente.
        // Se non è rispettato, non rilasciamo un intervallo potenzialmente appartenente a un altro run.
        if (!runs_.claim(base, rounded)) return 0;
        return base;
    }

    bool give(std::uint32_t base) {
        const auto bytes = runs_.run_bytes(base);
        if (!bytes || !provider_.release(base, bytes)) return false;
        return runs_.forget(base);
    }

    bool owns(std::uint32_t address) const noexcept { return runs_.owns(address); }
    std::uint32_t run_bytes(std::uint32_t base) const noexcept { return runs_.run_bytes(base); }
private:
    Provider& provider_;
    PageRuns32 runs_{};
};
} // namespace jet2::xbox360

