#pragma once
#include "Xbox360Disc.hpp"

namespace jet2::xbox360::disc {
// JSRF/Files/FileSection.hpp: count in +4, first entry in +0x10.
// Gli offset sono relativi alla sezione corrente, non al file esterno.
// Nessuna scrittura o relocation; il buffer resta di proprietà del chiamante.
struct SectionEntry {
    std::uint32_t offset=0, next=0, size=0;
    const std::uint8_t* payload=nullptr;
};

class SectionCursor {
    const std::uint8_t* bytes_=nullptr;
    std::size_t size_=0, at_=0x10;
    std::uint32_t remaining_=0;

    static bool decode(const std::uint8_t* bytes, std::size_t size,
                       std::size_t at, bool hasNext, SectionEntry& out) {
        View v(bytes,size);
        if (!v.fits(at,0x10)) return false;
        SectionEntry e{};
        if (!v.le32(at,e.offset) || !v.le32(at+4,e.next) || !v.le32(at+8,e.size)) return false;
        if (e.size!=0) {
            if (e.offset<0x10 || !v.fits(e.offset,e.size)) return false;
            if (e.offset<at+0x10 && std::size_t(e.offset)+e.size>at) return false;
            e.payload=bytes+e.offset;
        }
        // Una catena fisicamente crescente impedisce cicli / record sovrapposti.
        // Il valore next dell'ultimo record non viene dereferenziato.
        if (hasNext && (e.next<at+0x10 || !v.fits(e.next,0x10))) return false;
        out=e;
        return true;
    }

public:
    bool open(const void* bytes, std::size_t size) {
        bytes_=nullptr; size_=0; at_=0x10; remaining_=0;
        auto raw=static_cast<const std::uint8_t*>(bytes);
        View v(raw,size);
        std::uint32_t count=0;
        if (!v.fits(0,0x10) || !v.le32(4,count) ||
            count>(size-0x10)/0x10) return false;
        std::size_t at=0x10;
        // Preflight completo prima di esporre un singolo record.
        for (std::uint32_t i=0; i<count; ++i) {
            SectionEntry e{};
            if (!decode(raw,size,at,i+1<count,e)) return false;
            at=e.next;
        }
        bytes_=raw; size_=size; remaining_=count;
        return true;
    }
    std::uint32_t remaining() const { return remaining_; }
    bool next(SectionEntry& out) {
        if (!remaining_) return false;
        SectionEntry e{};
        if (!decode(bytes_,size_,at_,remaining_>1,e)) {
            remaining_=0; return false;
        }
        at_=e.next; --remaining_; out=e; return true;
    }
};
} // namespace jet2::xbox360::disc
