#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>

namespace jet2::xbox360::graphics {
// Avvio specifico per vulkan4xenon: nessuna libreria SDL o chiamata Vulkan 1.1.
// Il chiamante possiede instance/surface e li distrugge nell'ordine inverso.
struct Display {
    VkSurfaceKHR surface=VK_NULL_HANDLE;
    VkExtent2D extent{};
    std::uint32_t refresh_millihz=0;
};
template<class T>
T proc(PFN_vkGetInstanceProcAddr get, VkInstance instance, const char* name) {
    return get ? reinterpret_cast<T>(get(instance,name)) : nullptr;
}
inline VkResult create_instance(PFN_vkGetInstanceProcAddr get, bool display, VkInstance& instance) {
    instance=VK_NULL_HANDLE;
    auto create=proc<PFN_vkCreateInstance>(get,VK_NULL_HANDLE,"vkCreateInstance");
    if (!create) return VK_ERROR_INITIALIZATION_FAILED;
    const char* extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_DISPLAY_EXTENSION_NAME};
    VkApplicationInfo app{};
    app.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName="Jet2 Xbox 360";
    app.apiVersion=VK_API_VERSION_1_0;
    VkInstanceCreateInfo ci{};
    ci.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ci.pApplicationInfo=&app;
    ci.enabledExtensionCount=display?2:0;
    ci.ppEnabledExtensionNames=display?extensions:nullptr;
    return create(&ci,nullptr,&instance);
}
inline VkResult physical_device(PFN_vkGetInstanceProcAddr get, VkInstance instance, VkPhysicalDevice& physical) {
    physical=VK_NULL_HANDLE;
    auto enumerate=proc<PFN_vkEnumeratePhysicalDevices>(get,instance,"vkEnumeratePhysicalDevices");
    if (!enumerate) return VK_ERROR_INITIALIZATION_FAILED;
    // vulkan4xenon espone una sola GPU: non scegliere arbitrariamente un altro driver.
    std::uint32_t count=0;
    VkResult r=enumerate(instance,&count,nullptr);
    if (r!=VK_SUCCESS) return r;
    if (count!=1) return VK_ERROR_INITIALIZATION_FAILED;
    r=enumerate(instance,&count,&physical);
    if (r!=VK_SUCCESS) return r;
    return count==1 && physical!=VK_NULL_HANDLE ? VK_SUCCESS : VK_ERROR_INITIALIZATION_FAILED;
}
inline VkResult create_display(PFN_vkGetInstanceProcAddr get, VkInstance instance, VkPhysicalDevice physical, Display& result) {
    result={};
    auto displays=proc<PFN_vkGetPhysicalDeviceDisplayPropertiesKHR>(get,instance,"vkGetPhysicalDeviceDisplayPropertiesKHR");
    auto modes=proc<PFN_vkGetDisplayModePropertiesKHR>(get,instance,"vkGetDisplayModePropertiesKHR");
    auto planes=proc<PFN_vkGetPhysicalDeviceDisplayPlanePropertiesKHR>(get,instance,"vkGetPhysicalDeviceDisplayPlanePropertiesKHR");
    auto caps=proc<PFN_vkGetDisplayPlaneCapabilitiesKHR>(get,instance,"vkGetDisplayPlaneCapabilitiesKHR");
    auto surface=proc<PFN_vkCreateDisplayPlaneSurfaceKHR>(get,instance,"vkCreateDisplayPlaneSurfaceKHR");
    if (!displays || !modes || !planes || !caps || !surface) return VK_ERROR_EXTENSION_NOT_PRESENT;
    std::uint32_t count=0;
    VkResult r=displays(physical,&count,nullptr);
    if (r!=VK_SUCCESS) return r;
    if (count!=1) return VK_ERROR_INITIALIZATION_FAILED;
    VkDisplayPropertiesKHR d{};
    if ((r=displays(physical,&count,&d))!=VK_SUCCESS) return r;
    if (count!=1 || !d.display || !(d.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR)) return VK_ERROR_INITIALIZATION_FAILED;
    count=0;
    if ((r=modes(physical,d.display,&count,nullptr))!=VK_SUCCESS) return r;
    if (count!=1) return VK_ERROR_INITIALIZATION_FAILED;
    VkDisplayModePropertiesKHR m{};
    if ((r=modes(physical,d.display,&count,&m))!=VK_SUCCESS) return r;
    if (count!=1 || !m.displayMode || m.parameters.visibleRegion.width!=1280 ||
        m.parameters.visibleRegion.height!=720) return VK_ERROR_INITIALIZATION_FAILED;
    count=0;
    if ((r=planes(physical,&count,nullptr))!=VK_SUCCESS) return r;
    if (count!=1) return VK_ERROR_INITIALIZATION_FAILED;
    VkDisplayPlanePropertiesKHR p{};
    if ((r=planes(physical,&count,&p))!=VK_SUCCESS) return r;
    if (count!=1 || p.currentDisplay!=d.display) return VK_ERROR_INITIALIZATION_FAILED;
    VkDisplayPlaneCapabilitiesKHR pc{};
    if ((r=caps(physical,m.displayMode,0,&pc))!=VK_SUCCESS) return r;
    if (!(pc.supportedAlpha & VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR)) return VK_ERROR_INITIALIZATION_FAILED;
    VkDisplaySurfaceCreateInfoKHR ci{};
    ci.sType=VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR;
    ci.displayMode=m.displayMode;
    ci.planeIndex=0;
    ci.planeStackIndex=p.currentStackIndex;
    ci.transform=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    ci.globalAlpha=1.0f;
    ci.alphaMode=VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
    ci.imageExtent=m.parameters.visibleRegion;
    VkSurfaceKHR handle=VK_NULL_HANDLE;
    if ((r=surface(instance,&ci,nullptr,&handle))!=VK_SUCCESS) return r;
    if (!handle) return VK_ERROR_INITIALIZATION_FAILED;
    result={handle,ci.imageExtent,m.parameters.refreshRate};
    return VK_SUCCESS;
}
// Parametri per la swapchain: l'API del renderer può restare quella di Jet2.
// Il chiamante deve avere interrogato i formati/mode e verificato BGRA8/FIFO.
inline VkResult swapchain_info(VkSurfaceKHR surface, const VkSurfaceCapabilitiesKHR& caps,
                              VkSwapchainKHR previous, VkSwapchainCreateInfoKHR& result) {
    result={};
    if (!surface || caps.currentExtent.width!=1280 || caps.currentExtent.height!=720 ||
        !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) ||
        !(caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) ||
        !(caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ||
        caps.maxImageArrayLayers<1 ||
        (caps.maxImageCount && caps.maxImageCount<caps.minImageCount)) return VK_ERROR_INITIALIZATION_FAILED;
    auto n=caps.minImageCount>2?caps.minImageCount:2;
    if (caps.maxImageCount && n>caps.maxImageCount) n=caps.maxImageCount;
    if (!n) return VK_ERROR_INITIALIZATION_FAILED;
    result.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    result.surface=surface;
    result.minImageCount=n;
    result.imageFormat=VK_FORMAT_B8G8R8A8_UNORM;
    result.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    result.imageExtent=caps.currentExtent;
    result.imageArrayLayers=1;
    result.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    result.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;
    result.preTransform=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    result.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    result.presentMode=VK_PRESENT_MODE_FIFO_KHR;
    result.clipped=VK_TRUE;
    result.oldSwapchain=previous;
    return VK_SUCCESS;
}
} // namespace jet2::xbox360::graphics
