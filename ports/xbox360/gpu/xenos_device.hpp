#pragma once
#include "xenos_bootstrap.hpp"
#include <cstdint>

namespace jet2::xbox360::graphics {
struct Device {
    VkDevice handle=VK_NULL_HANDLE;
    VkQueue queue=VK_NULL_HANDLE;
    std::uint32_t family=0;
};
struct DeviceFeatures {
    bool anisotropy=false;
    bool wireframe=false;
};
// Vulkan4Xenon: una sola famiglia/queue grafica, nessuna feature implicita.
// surface è facoltativa: per il readback offscreen non serve WSI.
inline VkResult create_device(PFN_vkGetInstanceProcAddr get, VkInstance instance,
                              VkPhysicalDevice physical, VkSurfaceKHR surface,
                              DeviceFeatures features, Device& result) {
    result={};
    if (!instance || !physical) return VK_ERROR_INITIALIZATION_FAILED;
    const auto families=proc<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(get,instance,"vkGetPhysicalDeviceQueueFamilyProperties");
    const auto query=proc<PFN_vkGetPhysicalDeviceFeatures>(get,instance,"vkGetPhysicalDeviceFeatures");
    const auto create=proc<PFN_vkCreateDevice>(get,instance,"vkCreateDevice");
    const auto destroy=proc<PFN_vkDestroyDevice>(get,instance,"vkDestroyDevice");
    const auto queue=proc<PFN_vkGetDeviceQueue>(get,instance,"vkGetDeviceQueue");
    if (!families || !query || !create || !destroy || !queue) return VK_ERROR_INITIALIZATION_FAILED;
    std::uint32_t count=0;
    families(physical,&count,nullptr);
    if (count!=1) return VK_ERROR_INITIALIZATION_FAILED;
    VkQueueFamilyProperties family{};
    families(physical,&count,&family);
    if (count!=1 || !family.queueCount || !(family.queueFlags & VK_QUEUE_GRAPHICS_BIT)) return VK_ERROR_INITIALIZATION_FAILED;
    if (surface) {
        const auto support=proc<PFN_vkGetPhysicalDeviceSurfaceSupportKHR>(get,instance,"vkGetPhysicalDeviceSurfaceSupportKHR");
        if (!support) return VK_ERROR_EXTENSION_NOT_PRESENT;
        VkBool32 present=VK_FALSE;
        const auto status=support(physical,0,surface,&present);
        if (status!=VK_SUCCESS) return status;
        if (!present) return VK_ERROR_INITIALIZATION_FAILED;
    }
    VkPhysicalDeviceFeatures available{};
    query(physical,&available);
    if ((features.anisotropy && !available.samplerAnisotropy) ||
        (features.wireframe && !available.fillModeNonSolid)) return VK_ERROR_FEATURE_NOT_PRESENT;
    VkPhysicalDeviceFeatures enabled{};
    enabled.samplerAnisotropy=features.anisotropy?VK_TRUE:VK_FALSE;
    enabled.fillModeNonSolid=features.wireframe?VK_TRUE:VK_FALSE;
    const float priority=1.0f;
    VkDeviceQueueCreateInfo qi{};
    qi.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qi.queueFamilyIndex=0;
    qi.queueCount=1;
    qi.pQueuePriorities=&priority;
    const char* extension=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo ci{};
    ci.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    ci.queueCreateInfoCount=1;
    ci.pQueueCreateInfos=&qi;
    ci.pEnabledFeatures=&enabled;
    ci.enabledExtensionCount=surface?1:0;
    ci.ppEnabledExtensionNames=surface?&extension:nullptr;
    VkDevice d=VK_NULL_HANDLE;
    const auto status=create(physical,&ci,nullptr,&d);
    if (status!=VK_SUCCESS) return status;
    if (!d) return VK_ERROR_INITIALIZATION_FAILED;
    VkQueue q=VK_NULL_HANDLE;
    queue(d,0,0,&q);
    if (!q) {
        destroy(d,nullptr);
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    result={d,q,0};
    return VK_SUCCESS;
}
// Per il readback preferisce memoria cached, ma soltanto fra i tipi ammessi
// dai requirements della risorsa. Non presume una GPU/CPU memoryTypeIndex.
constexpr std::uint32_t memory_type(const VkPhysicalDeviceMemoryProperties& m,
                                   std::uint32_t allowed,
                                   VkMemoryPropertyFlags required,
                                   VkMemoryPropertyFlags preferred=0) {
    std::uint32_t fallback=UINT32_MAX;
    for (std::uint32_t i=0; i<m.memoryTypeCount && i<VK_MAX_MEMORY_TYPES; ++i) {
        if (!(allowed & (std::uint32_t(1)<<i))) continue;
        const auto flags=m.memoryTypes[i].propertyFlags;
        if ((flags & required)!=required) continue;
        if ((flags & preferred)==preferred) return i;
        if (fallback==UINT32_MAX) fallback=i;
    }
    return fallback;
}
} // namespace jet2::xbox360::graphics
