// ABI C del catalogo shader generato offline. Non contiene asset di gioco.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct XenosShaderEntry {
    uint64_t source_hash;
    uint32_t source_crc32;
    uint32_t source_bytes;
    uint8_t stage; // 0 vertex, 1 pixel
    uint8_t uniform_mask; // b0/b1
    uint8_t texture_mask; // bit tN, binding N+2
    uint8_t sampler_for_texture[4]; // sM, 255 se assente
    const uint32_t* spirv;
    size_t spirv_bytes;
} XenosShaderEntry;
extern const XenosShaderEntry jet2_shader_entries[];
extern const size_t jet2_shader_entry_count;
#ifdef __cplusplus
}
#endif
