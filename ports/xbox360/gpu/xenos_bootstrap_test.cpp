#include "xenos_bootstrap.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace jet2::xbox360::graphics;
template<class T> T handle(std::uintptr_t v) { return reinterpret_cast<T>(v); }
static bool show=true, empty=false, wrong_extent=false, fail_surface=false;
static VkInstance ii=handle<VkInstance>(1);
static VkPhysicalDevice pp=handle<VkPhysicalDevice>(2);
static VkDisplayKHR dd=handle<VkDisplayKHR>(3);
static VkDisplayModeKHR mm=handle<VkDisplayModeKHR>(4);
static VkSurfaceKHR ss=handle<VkSurfaceKHR>(5);
static VkResult VKAPI_CALL create(const VkInstanceCreateInfo* c,const VkAllocationCallbacks*,VkInstance* out) {
    assert(c->pApplicationInfo->apiVersion==VK_API_VERSION_1_0 && c->enabledLayerCount==0);
    assert(c->enabledExtensionCount==(show?2:0));
    if (show) assert(!strcmp(c->ppEnabledExtensionNames[1],VK_KHR_DISPLAY_EXTENSION_NAME));
    *out=ii;return VK_SUCCESS;
}
static VkResult VKAPI_CALL devices(VkInstance i,uint32_t* n,VkPhysicalDevice* out) { assert(i==ii); *n=1;if(out)*out=pp;return VK_SUCCESS; }
static VkResult VKAPI_CALL displays(VkPhysicalDevice p,uint32_t* n,VkDisplayPropertiesKHR* d) {
    assert(p==pp); *n=empty?0:1;if(d&&*n){d->display=dd;d->supportedTransforms=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;}return VK_SUCCESS;
}
static VkResult VKAPI_CALL modes(VkPhysicalDevice p,VkDisplayKHR d,uint32_t* n,VkDisplayModePropertiesKHR* m) {
    assert(p==pp&&d==dd);*n=1;if(m){m->displayMode=mm;m->parameters.visibleRegion={wrong_extent?640u:1280u,720};m->parameters.refreshRate=60000;}return VK_SUCCESS;
}
static VkResult VKAPI_CALL planes(VkPhysicalDevice p,uint32_t* n,VkDisplayPlanePropertiesKHR* x) {
    assert(p==pp);*n=1;if(x)x->currentDisplay=dd;return VK_SUCCESS;
}
static VkResult VKAPI_CALL caps(VkPhysicalDevice p,VkDisplayModeKHR m,uint32_t idx,VkDisplayPlaneCapabilitiesKHR* c) {
    assert(p==pp&&m==mm&&idx==0);c->supportedAlpha=VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;return VK_SUCCESS;
}
static VkResult VKAPI_CALL surface(VkInstance i,const VkDisplaySurfaceCreateInfoKHR* c,const VkAllocationCallbacks*,VkSurfaceKHR* out) {
    assert(i==ii&&c->planeIndex==0&&c->imageExtent.width==1280&&c->imageExtent.height==720&&c->displayMode==mm);
    if(fail_surface)return VK_ERROR_INITIALIZATION_FAILED;
    *out=ss;return VK_SUCCESS;
}
static PFN_vkVoidFunction VKAPI_CALL get(VkInstance,const char* s) {
#define MAP(n,f) if(!strcmp(s,#n))return reinterpret_cast<PFN_vkVoidFunction>(f)
    MAP(vkCreateInstance,create);MAP(vkEnumeratePhysicalDevices,devices);
    MAP(vkGetPhysicalDeviceDisplayPropertiesKHR,displays);MAP(vkGetDisplayModePropertiesKHR,modes);
    MAP(vkGetPhysicalDeviceDisplayPlanePropertiesKHR,planes);MAP(vkGetDisplayPlaneCapabilitiesKHR,caps);
    MAP(vkCreateDisplayPlaneSurfaceKHR,surface);
#undef MAP
    return nullptr;
}
int main() {
    VkInstance i{}; assert(create_instance(get,true,i)==VK_SUCCESS&&i==ii);
    show=false; assert(create_instance(get,false,i)==VK_SUCCESS);
    assert(create_instance(nullptr,true,i)==VK_ERROR_INITIALIZATION_FAILED&&!i);
    VkPhysicalDevice p{}; assert(physical_device(get,ii,p)==VK_SUCCESS&&p==pp);
    Display d{};assert(create_display(get,ii,p,d)==VK_SUCCESS&&d.surface==ss&&d.refresh_millihz==60000);
    empty=true;assert(create_display(get,ii,p,d)==VK_ERROR_INITIALIZATION_FAILED&&!d.surface);empty=false;
    wrong_extent=true;assert(create_display(get,ii,p,d)==VK_ERROR_INITIALIZATION_FAILED&&!d.surface);wrong_extent=false;
    fail_surface=true;assert(create_display(get,ii,p,d)==VK_ERROR_INITIALIZATION_FAILED&&!d.surface);
    VkSurfaceCapabilitiesKHR c{}; c.minImageCount=1;c.maxImageCount=3;c.currentExtent={1280,720};
    c.maxImageArrayLayers=1;c.supportedUsageFlags=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    c.supportedTransforms=VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;c.supportedCompositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    VkSwapchainCreateInfoKHR sc{};assert(swapchain_info(ss,c,VK_NULL_HANDLE,sc)==VK_SUCCESS&&sc.minImageCount==2&&sc.presentMode==VK_PRESENT_MODE_FIFO_KHR);
    c.maxImageCount=1;assert(swapchain_info(ss,c,VK_NULL_HANDLE,sc)==VK_SUCCESS&&sc.minImageCount==1);
    c.supportedUsageFlags=0;assert(swapchain_info(ss,c,VK_NULL_HANDLE,sc)==VK_ERROR_INITIALIZATION_FAILED);
    std::puts("PASS: Vulkan 1.0, display native/failure, swapchain BGRA8/FIFO, no SDL");
}
