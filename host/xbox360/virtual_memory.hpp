#pragma once
#include "page_runs.hpp"

namespace jet2::xbox360 {
// Costanti separate dagli header Win32 e xsdk, che dichiarano tipi omonimi.
namespace vm {
constexpr std::uint32_t commit = 0x1000;
constexpr std::uint32_t reserve = 0x2000;
constexpr std::uint32_t decommit = 0x4000;
constexpr std::uint32_t release = 0x8000;
constexpr std::uint32_t no_access = 1;
constexpr std::uint32_t read_only = 2;
constexpr std::uint32_t read_write = 4;
constexpr std::uint32_t page_size = 4096;
}

// Lo spazio è gestito esclusivamente dal provider, che deve riservare run disgiunti,
// con base a 64 KiB e dimensione esatta. Non mescolare queste riserve raw con mmap/newlib.
template<class Provider, class Mutex>
class VirtualMemory32 {
public:
    constexpr VirtualMemory32(Provider& provider, Mutex& mutex) noexcept : provider_(provider), mutex_(mutex) {}
    VirtualMemory32(const VirtualMemory32&) = delete;
    VirtualMemory32& operator=(const VirtualMemory32&) = delete;

    std::uint32_t allocate(std::uint32_t address, std::uint64_t bytes, std::uint32_t type, std::uint32_t protection) {
        const auto state = encode(protection);
        if (!state || !bytes) return 0;
        Guard guard(mutex_);
        if (!address) {
            if (type != vm::reserve && type != vm::commit && type != (vm::reserve | vm::commit)) return 0;
            std::uint32_t length = 0;
            if (!PageRuns32::round_size(bytes, length)) return 0;
            const auto base = provider_.reserve(length, protection);
            if (!base) return 0;
            // Il limite esclude un end a 2^32: il callback WideBlockFreed usa size_t nativo.
            if (length > UINT32_MAX - base || !runs_.claim(base, length)) return 0;
            if ((type & vm::commit) != 0) {
                Range range{};
                if (!page_range(base, bytes, range) || !provider_.commit(range.address, range.bytes, protection)) {
                    // In caso di errore di release manteniamo la riserva in quarantena.
                    if (provider_.release(base, length)) (void)runs_.forget(base);
                    else set_releasing(base, true);
                    return 0;
                }
                set_range(range, state);
            }
            return base;
        }
        // Un indirizzo fisso per una nuova riserva non è richiesto dai call-site Jet2.
        if (type != vm::commit) return 0;
        Range range{};
        if (!checked_range(address, bytes, range)) return 0;
        // La commit ripetuta non altera i dati o la protezione già assegnata.
        // Il caso misto viene rifiutato, non trasformato in una falsa commit riuscita.
        bool all_reserved = true, all_same = true;
        for_pages(range, [&](std::uint32_t p) {
            all_reserved = all_reserved && get_page(p) == 0;
            all_same = all_same && get_page(p) == state;
        });
        if (all_same) return range.address;
        if (!all_reserved || !provider_.commit(range.address, range.bytes, protection)) return 0;
        set_range(range, state);
        return range.address;
    }

    // Callback eseguito fuori dal lock per permettere WideBlockFreed -> delete -> free.
    // Una riserva in rilascio rimane di proprietà del gioco ma non accetta mutazioni.
    template<class BeforeRelease>
    bool free(std::uint32_t address, std::uint64_t bytes, std::uint32_t type, BeforeRelease before_release) {
        if (!address) return false;
        if (type == vm::release) {
            if (bytes != 0) return false;
            std::uint32_t length = 0;
            {
                Guard guard(mutex_);
                length = runs_.run_bytes(address);
                if (!length || is_releasing(address)) return false;
                set_releasing(address, true);
            }
            before_release(address, length); // non deve sollevare eccezioni
            Guard guard(mutex_);
            const bool ok = provider_.release(address, length);
            if (ok) {
                set_range(Range{address, length}, 0);
                (void)runs_.forget(address);
            }
            // Se il rilascio fallisce, la riserva resta tracciata e può essere ritentata.
            set_releasing(address, false);
            return ok;
        }
        if (type != vm::decommit) return false;
        Guard guard(mutex_);
        Range range{};
        if (!bytes) {
            const auto length = runs_.run_bytes(address);
            if (!length || is_releasing(address)) return false;
            range = {address, length};
        } else if (!checked_range(address, bytes, range)) return false;
        // Il provider raw rilascia pagine committate, mantenendo la riserva per il recommit.
        if (!provider_.decommit(range.address, range.bytes)) return false;
        set_range(range, 0);
        return true;
    }

    bool protect(std::uint32_t address, std::uint64_t bytes, std::uint32_t protection, std::uint32_t& old) {
        const auto state = encode(protection);
        if (!state) return false;
        Guard guard(mutex_);
        Range range{};
        if (!checked_range(address, bytes, range)) return false;
        bool committed = true;
        for_pages(range, [&](std::uint32_t p) { committed = committed && get_page(p) != 0; });
        if (!committed) return false;
        const auto prior = decode(get_page(range.address / vm::page_size));
        if (!provider_.protect(range.address, range.bytes, protection)) return false;
        set_range(range, state);
        old = prior;
        return true;
    }

    bool owns(std::uint32_t address) {
        Guard guard(mutex_);
        return runs_.owns(address);
    }
    std::uint32_t run_bytes(std::uint32_t base) {
        Guard guard(mutex_);
        return runs_.run_bytes(base);
    }
    bool readable(std::uint32_t address, std::uint64_t bytes) {
        Guard guard(mutex_);
        Range range{};
        if (!checked_range(address, bytes, range)) return false;
        bool ok = true;
        for_pages(range, [&](std::uint32_t p) { ok = ok && get_page(p) >= 2; });
        return ok;
    }

private:
    struct Range { std::uint32_t address = 0, bytes = 0; };
    struct Guard {
        Mutex& mutex;
        explicit Guard(Mutex& m) : mutex(m) { mutex.lock(); }
        ~Guard() { mutex.unlock(); }
    };
    Provider& provider_;
    Mutex& mutex_;
    PageRuns32 runs_{};
    // Due bit per pagina da 4 KiB: 0=riservata, 1=NOACCESS, 2=READONLY, 3=READWRITE.
    static constexpr std::uint32_t page_count = 1 << 20;
    std::uint8_t states_[page_count / 4]{};
    std::uint8_t releasing_[PageRuns32::piece_count / 8]{};

    static std::uint8_t encode(std::uint32_t p) noexcept {
        return p == vm::no_access ? 1 : p == vm::read_only ? 2 : p == vm::read_write ? 3 : 0;
    }
    static std::uint32_t decode(std::uint8_t p) noexcept {
        return p == 1 ? vm::no_access : p == 2 ? vm::read_only : p == 3 ? vm::read_write : 0;
    }
    static bool page_range(std::uint32_t address, std::uint64_t bytes, Range& out) noexcept {
        if (!address || !bytes || bytes > UINT32_MAX - std::uint64_t(address)) return false;
        const auto lo = address & ~std::uint32_t(vm::page_size - 1);
        const auto hi = (std::uint64_t(address) + bytes + vm::page_size - 1) & ~std::uint64_t(vm::page_size - 1);
        if (hi > UINT32_MAX || hi <= lo) return false;
        out = {lo, static_cast<std::uint32_t>(hi - lo)};
        return true;
    }
    bool checked_range(std::uint32_t address, std::uint64_t bytes, Range& out) const noexcept {
        if (!page_range(address, bytes, out)) return false;
        const auto base = runs_.base_of(out.address);
        if (!base || is_releasing(base)) return false;
        const auto end = std::uint64_t(base) + runs_.run_bytes(base);
        return std::uint64_t(out.address) + out.bytes <= end;
    }
    template<class F> static void for_pages(const Range& range, F f) {
        const auto start = range.address / vm::page_size;
        const auto count = range.bytes / vm::page_size;
        for (auto i = start; i < start + count; ++i) f(i);
    }
    std::uint8_t get_page(std::uint32_t i) const noexcept {
        return (states_[i / 4] >> ((i % 4) * 2)) & 3;
    }
    void set_range(const Range& range, std::uint8_t state) noexcept {
        for_pages(range, [&](std::uint32_t i) {
            const auto shift = (i % 4) * 2;
            auto& byte = states_[i / 4];
            byte = static_cast<std::uint8_t>((byte & ~(3 << shift)) | (state << shift));
        });
    }
    bool is_releasing(std::uint32_t base) const noexcept {
        const auto i = base / PageRuns32::piece;
        return (releasing_[i / 8] >> (i % 8)) & 1;
    }
    void set_releasing(std::uint32_t base, bool value) noexcept {
        const auto i = base / PageRuns32::piece;
        const auto mask = std::uint8_t(1) << (i % 8);
        if (value) releasing_[i / 8] |= mask;
        else releasing_[i / 8] &= static_cast<std::uint8_t>(~mask);
    }
};
} // namespace jet2::xbox360
