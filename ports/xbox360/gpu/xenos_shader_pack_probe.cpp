#include "xenos_device.hpp"
#include "xenos_shader_cache.hpp"
#include "jet2_shader_pack_sample.h"
#include <vulkan4xenon.h>
#include <cstdio>
using namespace jet2::xbox360::graphics;
int main() {
    VkInstance instance=VK_NULL_HANDLE; VkPhysicalDevice physical=VK_NULL_HANDLE;
    Device device{};
    if(create_instance(vkGetInstanceProcAddr,false,instance)!=VK_SUCCESS ||
       physical_device(vkGetInstanceProcAddr,instance,physical)!=VK_SUCCESS ||
       create_device(vkGetInstanceProcAddr,instance,physical,VK_NULL_HANDLE,{},device)!=VK_SUCCESS) {
        std::puts("XENON PACK FAIL: init");return 1;
    }
    const auto before=v4x_shader_counts();
    unsigned stages[2]{},errors=0;
    for(std::size_t i=0;i<jet2_shader_entry_count;++i) {
        const auto& e=jet2_shader_entries[i];
        if(e.stage>1||!e.spirv||e.spirv_bytes<20||e.spirv[0]!=0x07230203||
           e.spirv[1]!=0x00010000||e.spirv_bytes%4){++errors;continue;}
        VkShaderModuleCreateInfo info{}; info.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize=e.spirv_bytes;info.pCode=e.spirv;
        VkShaderModule m=VK_NULL_HANDLE;
        if(vkCreateShaderModule(device.handle,&info,nullptr,&m)!=VK_SUCCESS||!m){++errors;continue;}
        ++stages[e.stage];vkDestroyShaderModule(device.handle,m,nullptr);
    }
    CachedShader vs{},ps{}; MaterialPlan plan{};
    VkDescriptorSetLayout layout=VK_NULL_HANDLE;VkDescriptorPool pool=VK_NULL_HANDLE;
    if(create_cached_shader(device.handle,0,sample_vs,sizeof(sample_vs),vs)!=VK_SUCCESS||
       create_cached_shader(device.handle,1,sample_ps,sizeof(sample_ps),ps)!=VK_SUCCESS||
       !build_material_plan(*vs.entry,*ps.entry,plan)||
       create_material_layout(device.handle,plan,layout)!=VK_SUCCESS||
       material_pool(device.handle,plan,1,pool)!=VK_SUCCESS) ++errors;
    else {
        VkDescriptorSetAllocateInfo alloc{};alloc.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        alloc.descriptorPool=pool;alloc.descriptorSetCount=1;alloc.pSetLayouts=&layout;
        VkDescriptorSet set=VK_NULL_HANDLE;
        if(vkAllocateDescriptorSets(device.handle,&alloc,&set)!=VK_SUCCESS||!set) ++errors;
    }
    if(pool)vkDestroyDescriptorPool(device.handle,pool,nullptr);
    if(layout)vkDestroyDescriptorSetLayout(device.handle,layout,nullptr);
    destroy_cached_shader(device.handle,vs);destroy_cached_shader(device.handle,ps);
    const auto after=v4x_shader_counts();
    const unsigned compiled=after.compiled-before.compiled,read=after.read-before.read;
    if(compiled||read||!stages[0]||!stages[1])++errors;
    std::printf("XENON PACK: vs=%u ps=%u runtime_compiled=%u runtime_read=%u errors=%u\n",stages[0],stages[1],compiled,read,errors);
    vkDestroyDevice(device.handle,nullptr);vkDestroyInstance(instance,nullptr);
    if(!errors)std::puts("XENON PACK PASS: real source lookup, native offline modules and descriptors");
    return errors?1:0;
}
