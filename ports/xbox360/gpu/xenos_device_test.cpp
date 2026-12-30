#include "xenos_device.hpp"
#include <cassert>
#include <cstring>
#include <type_traits>
#include <cstdio>
using namespace jet2::xbox360::graphics;
template<class T> T h(std::uintptr_t v) {
    if constexpr(std::is_pointer_v<T>) return reinterpret_cast<T>(v);
    else return static_cast<T>(v);
}
static const auto ins=h<VkInstance>(1);
static const auto phy=h<VkPhysicalDevice>(2);
static const auto dev=h<VkDevice>(3);
static const auto que=h<VkQueue>(4);
static const auto sur=h<VkSurfaceKHR>(5);
static bool available=true,can_present=true,expect_surface=false,return_queue=true;
static unsigned family_count=1,created=0,destroyed=0;
static VkResult result=VK_SUCCESS;
static void VKAPI_CALL families(VkPhysicalDevice p,std::uint32_t* n,VkQueueFamilyProperties* props) {
    assert(p==phy); *n=family_count;
    if (props) { assert(*n==1); props->queueCount=1;props->queueFlags=VK_QUEUE_GRAPHICS_BIT; }
}
static void VKAPI_CALL query(VkPhysicalDevice p,VkPhysicalDeviceFeatures* f) {
    assert(p==phy);*f={};f->samplerAnisotropy=available?VK_TRUE:VK_FALSE;
    f->fillModeNonSolid=available?VK_TRUE:VK_FALSE;
}
static VkResult VKAPI_CALL support(VkPhysicalDevice p,uint32_t family,VkSurfaceKHR s,VkBool32* out) {
    assert(p==phy&&family==0&&s==sur);*out=can_present?VK_TRUE:VK_FALSE;return VK_SUCCESS;
}
static VkResult VKAPI_CALL create(VkPhysicalDevice p,const VkDeviceCreateInfo* c,const VkAllocationCallbacks*,VkDevice* d) {
    assert(p==phy&&c->queueCreateInfoCount==1&&c->pQueueCreateInfos->queueCount==1&&
        c->pQueueCreateInfos->queueFamilyIndex==0&&c->pQueueCreateInfos->pQueuePriorities[0]==1.0f);
    assert(c->pNext==nullptr&&c->enabledLayerCount==0&&c->enabledExtensionCount==(expect_surface?1:0));
    if (expect_surface) assert(!strcmp(c->ppEnabledExtensionNames[0],VK_KHR_SWAPCHAIN_EXTENSION_NAME));
    assert(!c->pEnabledFeatures->robustBufferAccess);
    ++created;if(result==VK_SUCCESS)*d=dev;return result;
}
static void VKAPI_CALL getq(VkDevice d,uint32_t family,uint32_t index,VkQueue* q) {
    assert(d==dev&&family==0&&index==0);*q=return_queue?que:VK_NULL_HANDLE;
}
static void VKAPI_CALL destroy(VkDevice d,const VkAllocationCallbacks*){assert(d==dev);++destroyed;}
static PFN_vkVoidFunction VKAPI_CALL get(VkInstance i,const char* s) {
    assert(i==ins);
#define MAP(v,f) if (!strcmp(s,#v)) return reinterpret_cast<PFN_vkVoidFunction>(f)
    MAP(vkGetPhysicalDeviceQueueFamilyProperties,families);MAP(vkGetPhysicalDeviceFeatures,query);
    MAP(vkGetPhysicalDeviceSurfaceSupportKHR,support);MAP(vkCreateDevice,create);
    MAP(vkGetDeviceQueue,getq);MAP(vkDestroyDevice,destroy);
#undef MAP
    return nullptr;
}
int main() {
    Device d{};
    assert(create_device(get,ins,phy,VK_NULL_HANDLE,{},d)==VK_SUCCESS&&d.handle==dev&&d.queue==que);
    available=false;
    assert(create_device(get,ins,phy,VK_NULL_HANDLE,{true,false},d)==VK_ERROR_FEATURE_NOT_PRESENT&&!d.handle);
    expect_surface=true; can_present=false;
    assert(create_device(get,ins,phy,sur,{},d)==VK_ERROR_INITIALIZATION_FAILED);
    can_present=true; assert(create_device(get,ins,phy,sur,{},d)==VK_SUCCESS);
    assert(created==2);
    family_count=0;assert(create_device(get,ins,phy,sur,{},d)==VK_ERROR_INITIALIZATION_FAILED&&created==2);
    family_count=1;result=VK_ERROR_OUT_OF_DEVICE_MEMORY;
    assert(create_device(get,ins,phy,sur,{},d)==result&&!d.handle);
    result=VK_SUCCESS;return_queue=false;
    assert(create_device(get,ins,phy,sur,{},d)==VK_ERROR_INITIALIZATION_FAILED&&destroyed==1&&!d.handle);
    VkPhysicalDeviceMemoryProperties m{};m.memoryTypeCount=2;
    m.memoryTypes[0].propertyFlags=VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT|VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    m.memoryTypes[1].propertyFlags=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    constexpr auto required=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    assert(memory_type(m,3,required,VK_MEMORY_PROPERTY_HOST_CACHED_BIT)==1);
    assert(memory_type(m,1,required,VK_MEMORY_PROPERTY_HOST_CACHED_BIT)==0);
    assert(memory_type(m,2,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)==UINT32_MAX);
    assert(memory_type(m,0,required)==UINT32_MAX);
    std::puts("PASS: optional surface/device queue, feature validation, cleanup, memory type masks");
}
