// Test host dei file C del pacchetto completo, senza inizializzare Vulkan.
#include "xenos_shader_cache.hpp"
#include "jet2_shader_pack_sample.h"
#include <vulkan4xenon.h>
#include <cstdio>
#include <string>

using namespace jet2::xbox360::graphics;

static bool has_native_module(const XenosShaderEntry& entry) {
    if(!entry.spirv || entry.spirv_bytes<20 || entry.spirv_bytes%4 ||
       entry.spirv[0]!=0x07230203 || entry.spirv[1]!=0x00010000)return false;
    // V4X calcola FNV sui byte di ogni parola SPIR-V dal meno significativo.
    std::uint64_t hash=UINT64_C(0xcbf29ce484222325);
    for(std::size_t i=0;i<entry.spirv_bytes/4;++i)
        for(unsigned shift=0;shift<32;shift+=8)
            hash=(hash^std::uint8_t(entry.spirv[i]>>shift))*UINT64_C(0x100000001b3);
    for(std::uint32_t i=0;i<v4x_shader_bundle.count;++i) {
        const auto& module=v4x_shader_bundle.shaders[i];
        if(!module.instanced && module.spirv_hash==hash && module.spirv_size_bytes==entry.spirv_bytes)
            return module.container && module.container_size_bytes && module.container_size_bytes%4==0;
    }
    return false;
}

int main() {
    // Identità registrata da Xenia nel job 163478410678.
    const auto* ps=find_cached_shader(1,sample_ps,sizeof sample_ps);
    const auto* vs=find_cached_shader(0,sample_vs,sizeof sample_vs);
    MaterialPlan plan{};
    if(!ps || !vs || ps->source_hash!=UINT64_C(0x71525aef38fb9ce4) ||
       ps->source_crc32!=0xbdb4bf81 || ps->source_bytes!=1935 ||
       ps->uniform_mask!=2 || ps->texture_mask!=1 || ps->sampler_for_texture[0]!=0 ||
       !build_material_plan(*vs,*ps,plan)) {
        std::fputs("CStage: lookup o descrittori errati\n",stderr);
        return 1;
    }
    std::string changed(sample_ps,sizeof sample_ps);
    changed[0]^=1;
    if(find_cached_shader(0,sample_ps,sizeof sample_ps) ||
       find_cached_shader(1,sample_ps,sizeof sample_ps-1) ||
       find_cached_shader(1,changed.data(),changed.size()))return 2;
    for(std::size_t i=0;i<jet2_shader_entry_count;++i) {
        if(!has_native_module(jet2_shader_entries[i])) {
            std::fprintf(stderr,"Modulo Xenos mancante alla voce %zu\n",i);
            return 3;
        }
    }
    std::printf("JET2_STAGE_CATALOG_HOST PASS: %zu lookup, %u moduli Xenos\n",
                jet2_shader_entry_count,v4x_shader_bundle.count);
}
