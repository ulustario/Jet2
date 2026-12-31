#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace jet2::xbox360 {
// I modelli conservano DWORD nativi per SkinVertices; solo PBYTE4 del
// buffer grafico richiede le componenti in ordine logico, dal bit 0.
inline bool serialize_model_bone_indices(void* buffer, size_t count,
                                         size_t stride, uint32_t layout) {
    // Solo il layout a due ossa confermato da CLayeredModel/ReadDrawKind.
    // Kind 6 include anche il controllo del batch 0x1206: non è un indice
    // osso. I kind 6/10/12 restano invariati fino ad audit dedicato.
    if ((layout & 0x100E) != 0x1008) return true;
    constexpr size_t offset = 16;
    if (!count) return true;
    if (!buffer || stride < offset + 4 || count > SIZE_MAX / stride ||
        count * stride > UINTPTR_MAX - reinterpret_cast<uintptr_t>(buffer)) return false;
    auto* out = static_cast<uint8_t*>(buffer) + offset;
    for (size_t i = 0; i < count; ++i) {
        uint32_t word;
        auto* p = out + i * stride;
        memcpy(&word, p, sizeof word);
        for (unsigned lane = 0; lane < 4; ++lane)
            p[lane] = static_cast<uint8_t>(word >> (8 * lane));
    }
    return true;
}
}
