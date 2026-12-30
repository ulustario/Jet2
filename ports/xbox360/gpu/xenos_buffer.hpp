#pragma once
#include "xenos_device.hpp"
#include <cstring>
namespace jet2::xbox360::graphics {
inline VkResult upload_buffer(VkDevice d,const VkPhysicalDeviceMemoryProperties& memories,
        VkBufferUsageFlags usage,const void* bytes,std::size_t n,VkBuffer& buffer,VkDeviceMemory& memory) {
    VkBufferCreateInfo bc{};bc.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;bc.usage=usage;bc.size=n;
    auto r=vkCreateBuffer(d,&bc,nullptr,&buffer);if(r!=VK_SUCCESS)return r;
    VkMemoryRequirements req{};vkGetBufferMemoryRequirements(d,buffer,&req);
    auto type=memory_type(memories,req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        usage==VK_BUFFER_USAGE_TRANSFER_SRC_BIT?VK_MEMORY_PROPERTY_HOST_CACHED_BIT:0);
    if(type==UINT32_MAX)return VK_ERROR_FEATURE_NOT_PRESENT;
    VkMemoryAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;ai.allocationSize=req.size;ai.memoryTypeIndex=type;
    r=vkAllocateMemory(d,&ai,nullptr,&memory);if(r!=VK_SUCCESS)return r;
    r=vkBindBufferMemory(d,buffer,memory,0);if(r!=VK_SUCCESS)return r;
    void* mapped=nullptr;r=vkMapMemory(d,memory,0,n,0,&mapped);if(r!=VK_SUCCESS)return r;
    if(!mapped)return VK_ERROR_MEMORY_MAP_FAILED;
    std::memcpy(mapped,bytes,n);vkUnmapMemory(d,memory);return VK_SUCCESS;
}
}
