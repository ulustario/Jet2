// Bridge reale per gpu::Device::CreateShader e Draw; isolato dal backend PC.
#pragma once
#include "xenos_shader_lookup.h"
#include <vulkan/vulkan.h>
#include <cstdint>
#include <cstddef>
namespace jet2::xbox360::graphics {
constexpr std::uint64_t source_hash(const char* source,std::size_t n) {
    std::uint64_t h=UINT64_C(0xcbf29ce484222325);
    for(std::size_t i=0;i<n;++i)h=(h^std::uint8_t(source[i]))*UINT64_C(0x100000001b3);
    return h;
}
constexpr std::uint32_t source_crc32(const char* source,std::size_t n) {
    std::uint32_t crc=0xffffffff;
    for(std::size_t i=0;i<n;++i) {
        crc^=std::uint8_t(source[i]);
        for(unsigned j=0;j<8;++j)crc=(crc>>1)^(crc&1?UINT32_C(0xedb88320):0);
    }
    return ~crc;
}
inline const XenosShaderEntry* find_cached_shader(unsigned stage,const char* source,std::size_t n) {
    if(stage>1||!source||n>UINT32_MAX)return nullptr;
    const auto h=source_hash(source,n);const auto crc=source_crc32(source,n);
    for(std::size_t i=0;i<jet2_shader_entry_count;++i) {
        const auto& e=jet2_shader_entries[i];
        if(e.stage==stage&&e.source_bytes==n&&e.source_hash==h&&e.source_crc32==crc)return &e;
    }
    return nullptr;
}
struct CachedShader { VkShaderModule module=VK_NULL_HANDLE;const XenosShaderEntry* entry=nullptr; };
inline VkResult create_cached_shader(VkDevice device,unsigned stage,const char* source,std::size_t n,CachedShader& shader) {
    shader={};
    const auto* entry=find_cached_shader(stage,source,n);
    if(!entry||!entry->spirv||entry->spirv_bytes<20||entry->spirv_bytes%4||
       entry->spirv[0]!=0x07230203||entry->spirv[1]!=0x00010000)return VK_ERROR_FEATURE_NOT_PRESENT;
    VkShaderModuleCreateInfo info{};info.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize=entry->spirv_bytes;info.pCode=entry->spirv;
    const auto result=vkCreateShaderModule(device,&info,nullptr,&shader.module);
    if(result==VK_SUCCESS)shader.entry=entry;
    return result;
}
inline void destroy_cached_shader(VkDevice d,CachedShader& shader) {
    if(shader.module)vkDestroyShaderModule(d,shader.module,nullptr);
    shader={};
}
struct MaterialPlan {
    VkShaderStageFlags stages[6]{}; // b0,b1,t0..3 combinati
    std::uint8_t sampler_for_texture[4]{255,255,255,255};
};
// Un binding texture ha un solo sampler. Se le due stage scelgono
// sampler diversi, rifiutare la draw (prossimo passo: generalizzare binding).
constexpr bool build_material_plan(const XenosShaderEntry& vs,const XenosShaderEntry& ps,MaterialPlan& out) {
    out={};
    if(vs.stage!=0||ps.stage!=1)return false;
    for(unsigned stage=0;stage<2;++stage) {
        const auto& e=stage?ps:vs;
        const auto flag=stage?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;
        if(e.uniform_mask&~3||e.texture_mask&~15)return false;
        for(unsigned i=0;i<2;++i)if(e.uniform_mask&(1u<<i))out.stages[i]|=flag;
        for(unsigned i=0;i<4;++i) {
            if(!(e.texture_mask&(1u<<i)))continue;
            const auto s=e.sampler_for_texture[i];
            if(s>=4||(out.stages[i+2]&&s!=out.sampler_for_texture[i]))return false;
            out.sampler_for_texture[i]=s;out.stages[i+2]|=flag;
        }
    }
    return true;
}
inline VkResult create_material_layout(VkDevice d,const MaterialPlan& plan,VkDescriptorSetLayout& layout) {
    VkDescriptorSetLayoutBinding bindings[6]{};
    unsigned n=0;
    for(unsigned i=0;i<6;++i)if(plan.stages[i]) {
        bindings[n++]={i,i<2?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,plan.stages[i],nullptr};
    }
    VkDescriptorSetLayoutCreateInfo info{};info.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    info.bindingCount=n;info.pBindings=bindings;
    return vkCreateDescriptorSetLayout(d,&info,nullptr,&layout);
}
inline VkResult material_pool(VkDevice d,const MaterialPlan& plan,std::uint32_t sets,VkDescriptorPool& pool) {
    if(!sets||sets>UINT32_MAX/6)return VK_ERROR_INITIALIZATION_FAILED;
    unsigned ubos=0,textures=0;
    for(unsigned i=0;i<6;++i)if(plan.stages[i]){if(i<2)++ubos;else ++textures;}
    VkDescriptorPoolSize sizes[2]{};unsigned n=0;
    if(ubos)sizes[n++]={VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,ubos*sets};
    if(textures)sizes[n++]={VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,textures*sets};
    VkDescriptorPoolCreateInfo info{};info.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    info.maxSets=sets;info.poolSizeCount=n;info.pPoolSizes=sizes;
    return vkCreateDescriptorPool(d,&info,nullptr,&pool);
}
// TextureView logical tN, sampler logical sM, uniform b0/b1; il chiamante
// sceglie oggetti reali (inclusi eventuali fallback espliciti) e ne mantiene
// la durata fino al fence. Niente descriptor pari a zero nascosti.
struct MaterialBindings {
    VkDescriptorBufferInfo uniform[2]{};
    VkImageView views[4]{};
    VkSampler samplers[4]{};
    VkImageLayout layouts[4]{VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
};
inline bool update_material(VkDevice d,VkDescriptorSet set,const MaterialPlan& plan,const MaterialBindings& input) {
    if(!set)return false;
    VkWriteDescriptorSet writes[6]{};
    VkDescriptorImageInfo images[4]{};
    unsigned n=0;
    for(unsigned i=0;i<6;++i) {
        if(!plan.stages[i])continue;
        auto& w=writes[n++];
        w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;w.dstSet=set;w.dstBinding=i;w.descriptorCount=1;
        if(i<2) {
            if(!input.uniform[i].buffer||!input.uniform[i].range)return false;
            w.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;w.pBufferInfo=&input.uniform[i];
        } else {
            const unsigned sampler=plan.sampler_for_texture[i-2];
            if(sampler>=4||!input.samplers[sampler]||!input.views[i-2])return false;
            images[i-2]={input.samplers[sampler],input.views[i-2],input.layouts[i-2]};
            w.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;w.pImageInfo=&images[i-2];
        }
    }
    if(n)vkUpdateDescriptorSets(d,n,writes,0,nullptr);
    return true;
}
}
