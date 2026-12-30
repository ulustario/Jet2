#pragma once
#include "Xbox360Disc.hpp"
#include <new>
#include <type_traits>

namespace jet2::xbox360::disc {
// Record originale: tre DWORD, seguiti dai nodi a 24 byte (posizione e normale).
// La struttura restituita possiede i nodi nella stessa allocazione, come richiesto
// da FreeBuiltRecord: nessun puntatore rimane riferito al buffer little-endian.
template<class Record, class Node>
Record* build_grind_path(const void* block, std::size_t size) {
    static_assert(std::is_trivially_destructible_v<Record> && std::is_trivially_destructible_v<Node>);
    static_assert(sizeof(Node) == 24 && alignof(Record) >= alignof(Node));
    View v(block, size);
    std::uint32_t offset=0, count=0, flags=0;
    if (!v.le32(0, offset) || !v.le32(4, count) || !v.le32(8, flags)) return nullptr;
    if (!offset || !v.array(offset, count, 24) ||
        count > (std::numeric_limits<std::size_t>::max() - sizeof(Record))/sizeof(Node)) count=0;
    auto* out = static_cast<Record*>(::operator new(sizeof(Record) + std::size_t(count)*sizeof(Node)));
    new (out) Record{};
    out->flags = flags;
    out->nodeCnt = count;
    out->nodes = count ? reinterpret_cast<Node*>(out + 1) : nullptr;
    for (std::size_t i=0; i<count; ++i) {
        auto* n = new (out->nodes+i) Node{};
        const auto at = std::size_t(offset) + i*24;
        v.f32(at, n->pos.x); v.f32(at+4, n->pos.y); v.f32(at+8, n->pos.z);
        v.f32(at+12, n->normal.x); v.f32(at+16, n->normal.y); v.f32(at+20, n->normal.z);
    }
    return out;
}
} // namespace jet2::xbox360::disc
