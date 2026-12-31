// Primo backend concreto gpu::Device per Vulkan4Xenon. Synchronous gate,
// offscreen: nessun percorso SDL o finto present. Solo build Xbox 360.
#include "gpu_xenos.hpp"
#include "../../ports/xbox360/gpu/xenos_device.hpp"
#include "../../ports/xbox360/gpu/xenos_draw_backend.hpp"

#include "../../ports/xbox360/gpu/xenos_expand_indices.hpp"
#include "../../ports/xbox360/gpu/xenos_geometry_cache.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>
#ifdef JET2_XENOS_DISPLAY
#include "jet2_present_sources.h"
#include "../../ports/xbox360/gpu/xenos_vblank.hpp"
#include "../../ports/xbox360/gpu/xenos_present_fit.hpp"
#include "../../ports/xbox360/gpu/xenos_present_native.h"
#include <time.h>
#endif
extern "C" bool Jet2TitleVisualTraceEnabled() __attribute__((weak));
namespace gpu {
namespace x=jet2::xbox360::graphics;
namespace {
struct Buffer {
    VkBuffer handle=VK_NULL_HANDLE; VkDeviceMemory memory=VK_NULL_HANDLE;
    VkDeviceSize bytes=0,allocation_bytes=0;
    void destroy(VkDevice d) {
        if(handle)vkDestroyBuffer(d,handle,nullptr);
        if(memory)vkFreeMemory(d,memory,nullptr);
        *this={};
    }
};
VkFormat format(Format f) {
    switch(f) {
    case FORMAT_BGRA8:return VK_FORMAT_B8G8R8A8_UNORM;
    case FORMAT_BC1:return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
    case FORMAT_BC2:return VK_FORMAT_BC2_UNORM_BLOCK;
    case FORMAT_BC3:return VK_FORMAT_BC3_UNORM_BLOCK;
    case FORMAT_DEPTH:return VK_FORMAT_D24_UNORM_S8_UINT;
    case FORMAT_FLOAT16:return VK_FORMAT_R16G16B16A16_SFLOAT;
    case FORMAT_HDR10:return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
    default:return VK_FORMAT_UNDEFINED;
    }
}
bool checked_size(std::size_t a,std::size_t b,std::size_t& out) {
    if(b&&a>SIZE_MAX/b)return false;
    out=a*b;return true;
}
// Fail closed: expanding indices changes Vulkan VertexIndex. Conservative
// detection includes legacy VertexId and member decoration.
bool reads_vertex_index(const XenosShaderEntry& entry) {
    const auto* words=entry.spirv;const auto n=entry.spirv_bytes/4;
    if(!words||n<5)return true;
    for(std::size_t i=5;i<n;) {
        const auto count=words[i]>>16,op=words[i]&0xffff;
        if(!count||count>n-i)return true;
        if(op==71&&count>=4&&words[i+2]==11&&(words[i+3]==5||words[i+3]==42))return true;
        if(op==72&&count>=5&&words[i+3]==11&&(words[i+4]==5||words[i+4]==42))return true;
        i+=count;
    }
    return false;
}
void fail(const char* operation) {
    std::fprintf(stderr,"JET2 XENOS DEVICE FAIL: %s\n",operation);
    std::abort();
}
}
struct Texture {
    TextureDesc desc{};
    VkFormat format=VK_FORMAT_UNDEFINED;
    VkImage image=VK_NULL_HANDLE;
    VkDeviceMemory memory=VK_NULL_HANDLE;
    VkImageView view=VK_NULL_HANDLE;
    VkImageAspectFlags aspect=VK_IMAGE_ASPECT_COLOR_BIT;
    bool initialized=false;
};
struct Shader { x::CachedShader cached{};uint16_t attributes=0; };
struct Geometry {
    Buffer vertices{},indices{};
    x::DrawGeometry native{};
    unsigned stride=0;
};
namespace {
struct Targets {
    VkRenderPass pass=VK_NULL_HANDLE;VkFramebuffer fb=VK_NULL_HANDLE;
    void destroy(VkDevice d) {
        if(fb)vkDestroyFramebuffer(d,fb,nullptr);
        if(pass)vkDestroyRenderPass(d,pass,nullptr);
        *this={};
    }
};
struct PipelineEntry {
    const Shader* vertex=nullptr;const Shader* pixel=nullptr;
    State state{};VkFormat colour=VK_FORMAT_UNDEFINED,depth=VK_FORMAT_UNDEFINED;
    unsigned stride=0;std::uint64_t used=0;
    x::DrawPipeline pipe{};VkDescriptorPool descriptors=VK_NULL_HANDLE;VkDescriptorSet set=VK_NULL_HANDLE;
    void destroy(VkDevice d) {
        if(descriptors)vkDestroyDescriptorPool(d,descriptors,nullptr);
        pipe.destroy(d);*this={};
    }
};
struct SamplerEntry {
    Sampler state{};VkSampler handle=VK_NULL_HANDLE;std::uint64_t used=0;
    void destroy(VkDevice d) {
        if(handle)vkDestroySampler(d,handle,nullptr);
        *this={};
    }
};
class XenosDevice final : public Device {
    VkInstance instance=VK_NULL_HANDLE;
    VkPhysicalDevice physical=VK_NULL_HANDLE;
    x::Device v{};
    VkPhysicalDeviceProperties props{};
    VkPhysicalDeviceMemoryProperties memory{};
    VkCommandPool pool=VK_NULL_HANDLE;
    VkCommandBuffer cmd=VK_NULL_HANDLE;
    bool expanded=false,af=false,wireframe=false,display_enabled=false;
    bool capture_enabled=false,capture_pending=false,capture_valid=false;
    UINT capture_width=0,capture_height=0;
    std::uint64_t capture_serial=0;
    Texture* capture_front=nullptr;
    x::Display display{};
    VkSwapchainKHR swapchain=VK_NULL_HANDLE;
    VkFence acquire_fence=VK_NULL_HANDLE;
    std::vector<Texture> fronts;
    std::uint32_t current_front=0;
    bool acquired=false;
    Shader* present_vs=nullptr;Shader* present_ps=nullptr;
    Geometry* present_geometry=nullptr;
    Shader* scale_ps[4]{};
    Texture* blank=nullptr;
    Sampler lastSamplers[4]{};
    // Cache limitate, solo oggetti reali già creati correttamente. Nessun
    // oggetto può essere in-flight: ogni submit attende la queue.
    std::array<PipelineEntry,128> pipelines{};
    std::array<SamplerEntry,64> sampler_cache{};
    Buffer uniform_scratch[2]{};
    x::GeometryCache<Geometry> geometry_cache{24u<<20,2u<<20};
    std::uint64_t cache_tick=0;XenosReuseStats reuse{};
    std::atomic_flag shaderLock=ATOMIC_FLAG_INIT;
    // Resource operations are synchronous. No resources are freed before
    // queue completion, even if a draw has thrown a Vulkan result.
    bool begin() {
        if(vkResetCommandPool(v.handle,pool,0)!=VK_SUCCESS)return false;
        VkCommandBufferBeginInfo ci{};ci.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        ci.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        return vkBeginCommandBuffer(cmd,&ci)==VK_SUCCESS;
    }
    bool end() {
        if(vkEndCommandBuffer(cmd)!=VK_SUCCESS)return false;
        VkSubmitInfo si{};si.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO;si.commandBufferCount=1;si.pCommandBuffers=&cmd;
        return vkQueueSubmit(v.queue,1,&si,VK_NULL_HANDLE)==VK_SUCCESS&&vkQueueWaitIdle(v.queue)==VK_SUCCESS;
    }
    bool allocate(const VkMemoryRequirements& req,VkMemoryPropertyFlags required,
                  VkMemoryPropertyFlags preferred,VkDeviceMemory& out) {
        const auto type=x::memory_type(memory,req.memoryTypeBits,required,preferred);
        if(type==UINT32_MAX||!req.size||req.size>SIZE_MAX)return false;
        VkMemoryAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;ai.memoryTypeIndex=type;ai.allocationSize=req.size;
        return vkAllocateMemory(v.handle,&ai,nullptr,&out)==VK_SUCCESS;
    }
    bool write_buffer(const Buffer& buffer,const void* source,std::size_t bytes) {
        if(!buffer.handle||!source||!bytes||bytes>buffer.bytes)return false;
        void* p=nullptr;
        if(vkMapMemory(v.handle,buffer.memory,0,bytes,0,&p)!=VK_SUCCESS)return false;
        std::memcpy(p,source,bytes);
        VkMappedMemoryRange r{};r.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
        r.memory=buffer.memory;r.size=VK_WHOLE_SIZE;
        const auto status=vkFlushMappedMemoryRanges(v.handle,1,&r);
        vkUnmapMemory(v.handle,buffer.memory);
        return status==VK_SUCCESS;
    }
    bool make_buffer(std::size_t bytes,VkBufferUsageFlags usage,const void* source,Buffer& out) {
        if(!bytes)return false;
        VkBufferCreateInfo bi{};bi.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;bi.size=bytes;bi.usage=usage;
        bi.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        if(vkCreateBuffer(v.handle,&bi,nullptr,&out.handle)!=VK_SUCCESS)return false;
        VkMemoryRequirements requirements{};vkGetBufferMemoryRequirements(v.handle,out.handle,&requirements);
        if(!allocate(requirements,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|((usage&VK_BUFFER_USAGE_TRANSFER_DST_BIT)?VK_MEMORY_PROPERTY_HOST_CACHED_BIT:0),out.memory)||
           vkBindBufferMemory(v.handle,out.handle,out.memory,0)!=VK_SUCCESS){out.destroy(v.handle);return false;}
        out.bytes=bytes;out.allocation_bytes=requirements.size;
        if(source&&!write_buffer(out,source,bytes)){out.destroy(v.handle);return false;}
        return true;
    }
    bool reuse_uniform(unsigned slot,const void* source,std::size_t bytes) {
        if(slot>=2||!source||!bytes||bytes>props.limits.maxUniformBufferRange)return false;
        auto& current=uniform_scratch[slot];
        if(current.handle&&current.bytes>=bytes)return write_buffer(current,source,bytes);
        // Crescita geometrica, cap al limite reale del device; solo due
        // buffer costanti riutilizzati, mai una cronologia per draw.
        std::size_t capacity=std::min<std::size_t>(256,props.limits.maxUniformBufferRange);
        while(capacity<bytes) {
            const auto upper=std::size_t(props.limits.maxUniformBufferRange);
            capacity=capacity>upper/2?upper:capacity*2;
        }
        Buffer next{};
        if(!make_buffer(capacity,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,nullptr,next))return false;
        if(!write_buffer(next,source,bytes)){next.destroy(v.handle);return false;}
        current.destroy(v.handle);current=next;++reuse.uniform_allocations;
        return true;
    }
    PipelineEntry* pipeline_for(const Draw& r,const Targets& target,unsigned stride) {
        const auto colour=r.colour->format,depth=r.depth?r.depth->format:VK_FORMAT_UNDEFINED;
        PipelineEntry* candidate=nullptr;
        for(auto& e:pipelines) {
            if(e.pipe.handle&&e.vertex==r.vertexShader&&e.pixel==r.pixelShader&&e.colour==colour&&
               e.depth==depth&&e.stride==stride&&!std::memcmp(&e.state,&r.state,sizeof(State))) {
                e.used=++cache_tick;++reuse.pipeline_hits;return &e;
            }
            if(!e.pipe.handle) {
                if(!candidate||candidate->pipe.handle)candidate=&e;
            } else if(!candidate||(candidate->pipe.handle&&e.used<candidate->used))candidate=&e;
        }
        if(!candidate)return nullptr;
        ++reuse.pipeline_misses;
        if(candidate->pipe.handle){candidate->destroy(v.handle);++reuse.pipeline_evictions;}
        // Compatibilità Vulkan: stessi attachment format/samples/subpass.
        // Load/store, framebuffer e renderPass handle possono cambiare.
        if(x::create_draw_pipeline(v.handle,target.pass,VK_SAMPLE_COUNT_1_BIT,r.state,r.depth!=nullptr,wireframe,r.stencilRef,
                r.vertexShader->cached,r.pixelShader->cached,r.vertexShader->attributes,stride,
                props.limits.maxVertexInputAttributes,candidate->pipe)!=VK_SUCCESS)return nullptr;
        if(x::material_pool(v.handle,candidate->pipe.material,1,candidate->descriptors)!=VK_SUCCESS) {
            candidate->destroy(v.handle);return nullptr;
        }
        VkDescriptorSetAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        ai.descriptorPool=candidate->descriptors;ai.descriptorSetCount=1;ai.pSetLayouts=&candidate->pipe.descriptors;
        if(vkAllocateDescriptorSets(v.handle,&ai,&candidate->set)!=VK_SUCCESS) {
            candidate->destroy(v.handle);return nullptr;
        }
        candidate->vertex=r.vertexShader;candidate->pixel=r.pixelShader;candidate->state=r.state;
        candidate->colour=colour;candidate->depth=depth;candidate->stride=stride;candidate->used=++cache_tick;
        return candidate;
    }
    VkSampler sampler_for(const Sampler& state) {
        SamplerEntry* candidate=nullptr;
        for(auto& e:sampler_cache) {
            if(e.handle&&!std::memcmp(&e.state,&state,sizeof state)) {
                e.used=++cache_tick;++reuse.sampler_hits;return e.handle;
            }
            if(!e.handle) {
                if(!candidate||candidate->handle)candidate=&e;
            } else if(!candidate||(candidate->handle&&e.used<candidate->used))candidate=&e;
        }
        if(!candidate)return VK_NULL_HANDLE;
        ++reuse.sampler_misses;
        VkSamplerCreateInfo si{};
        if(!x::sampler_info(state,af,si))return VK_NULL_HANDLE;
        VkSampler sampler=VK_NULL_HANDLE;
        if(vkCreateSampler(v.handle,&si,nullptr,&sampler)!=VK_SUCCESS)return VK_NULL_HANDLE;
        if(candidate->handle){candidate->destroy(v.handle);++reuse.sampler_evictions;}
        candidate->state=state;candidate->handle=sampler;candidate->used=++cache_tick;
        return sampler;
    }
    void barrier(Texture* t,VkImageLayout old_layout,VkImageLayout new_layout) {
        VkImageMemoryBarrier b{};b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.oldLayout=old_layout;b.newLayout=new_layout;b.image=t->image;
        b.srcAccessMask=old_layout==VK_IMAGE_LAYOUT_UNDEFINED?0:VK_ACCESS_MEMORY_WRITE_BIT;
        b.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.subresourceRange={t->aspect,0,t->desc.levels,0,t->desc.kind==KIND_CUBE?6u:1u};
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,nullptr,0,nullptr,1,&b);
    }
    bool create_targets(Texture* colour,Texture* depth,bool discard,Targets& t) {
        if(!colour||!colour->desc.target||colour->desc.format==FORMAT_DEPTH||
           (depth&&(!depth->desc.target||depth->desc.format!=FORMAT_DEPTH||
                    depth->desc.width!=colour->desc.width||depth->desc.height!=colour->desc.height)))return false;
        VkAttachmentDescription a[2]{};
        a[0].format=colour->format;a[0].samples=VK_SAMPLE_COUNT_1_BIT;
        a[0].loadOp=colour->initialized&&!discard?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        a[0].storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        a[0].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;a[0].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
        a[0].initialLayout=a[0].finalLayout=VK_IMAGE_LAYOUT_GENERAL;
        if(depth) {
            a[1]=a[0];a[1].format=depth->format;
            a[1].loadOp=depth->initialized?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            a[1].stencilLoadOp=a[1].loadOp;a[1].stencilStoreOp=VK_ATTACHMENT_STORE_OP_STORE;
        }
        const VkAttachmentReference c{0,VK_IMAGE_LAYOUT_GENERAL},z{1,VK_IMAGE_LAYOUT_GENERAL};
        VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&c;
        sub.pDepthStencilAttachment=depth?&z:nullptr;
        VkRenderPassCreateInfo ri{};ri.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;ri.attachmentCount=depth?2:1;
        ri.pAttachments=a;ri.subpassCount=1;ri.pSubpasses=&sub;
        if(vkCreateRenderPass(v.handle,&ri,nullptr,&t.pass)!=VK_SUCCESS)return false;
        const VkImageView views[]{colour->view,depth?depth->view:VK_NULL_HANDLE};
        VkFramebufferCreateInfo fi{};fi.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;fi.renderPass=t.pass;
        fi.attachmentCount=depth?2:1;fi.pAttachments=views;fi.width=colour->desc.width;fi.height=colour->desc.height;fi.layers=1;
        if(vkCreateFramebuffer(v.handle,&fi,nullptr,&t.fb)!=VK_SUCCESS){t.destroy(v.handle);return false;}
        return true;
    }
    void start_pass(const Targets& t,const Texture* c) {
        VkRenderPassBeginInfo ri{};ri.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        ri.renderPass=t.pass;ri.framebuffer=t.fb;ri.renderArea.extent={c->desc.width,c->desc.height};
        vkCmdBeginRenderPass(cmd,&ri,VK_SUBPASS_CONTENTS_INLINE);
    }
#ifdef JET2_XENOS_DISPLAY
    bool init_swapchain() {
        VkSurfaceCapabilitiesKHR caps{};
        if(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,display.surface,&caps)!=VK_SUCCESS)return false;
        uint32_t n=0;if(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,display.surface,&n,nullptr)!=VK_SUCCESS||!n)return false;
        std::vector<VkSurfaceFormatKHR> formats(n);
        if(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,display.surface,&n,formats.data())!=VK_SUCCESS)return false;
        bool bgra=false;for(const auto& f:formats)bgra|=f.format==VK_FORMAT_B8G8R8A8_UNORM&&f.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        n=0;if(vkGetPhysicalDeviceSurfacePresentModesKHR(physical,display.surface,&n,nullptr)!=VK_SUCCESS||!n)return false;
        std::vector<VkPresentModeKHR> modes(n);
        if(vkGetPhysicalDeviceSurfacePresentModesKHR(physical,display.surface,&n,modes.data())!=VK_SUCCESS)return false;
        bool fifo=false;for(auto mode:modes)fifo|=mode==VK_PRESENT_MODE_FIFO_KHR;
        VkSwapchainCreateInfoKHR ci{};
        if(!bgra||!fifo||x::swapchain_info(display.surface,caps,VK_NULL_HANDLE,ci)!=VK_SUCCESS||
           vkCreateSwapchainKHR(v.handle,&ci,nullptr,&swapchain)!=VK_SUCCESS)return false;
        n=0;if(vkGetSwapchainImagesKHR(v.handle,swapchain,&n,nullptr)!=VK_SUCCESS||!n||n>8)return false;
        std::vector<VkImage> images(n);
        if(vkGetSwapchainImagesKHR(v.handle,swapchain,&n,images.data())!=VK_SUCCESS)return false;
        fronts.resize(n);
        for(unsigned i=0;i<n;++i) {
            auto& t=fronts[i];t.image=images[i];t.format=ci.imageFormat;
            t.desc.width=ci.imageExtent.width;t.desc.height=ci.imageExtent.height;t.desc.target=true;
            VkImageViewCreateInfo vi{};vi.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            vi.image=t.image;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=t.format;
            vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            if(vkCreateImageView(v.handle,&vi,nullptr,&t.view)!=VK_SUCCESS)return false;
        }
        VkFenceCreateInfo fi{};fi.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        return vkCreateFence(v.handle,&fi,nullptr,&acquire_fence)==VK_SUCCESS;
    }
    bool init_compositor() {
        present_vs=CreateShader(STAGE_VERTEX,std::string(jet2_present_vs,sizeof(jet2_present_vs)),3);
        present_ps=CreateShader(STAGE_PIXEL,std::string(jet2_present_ps,sizeof(jet2_present_ps)),0);
        // Texture coordinate y cresce verso il basso. Fixture HLSL + DXC
        // invert-y rispetta la coordinata Vulkan, quindi clip -1 è sopra.
        constexpr float vertices[]{
            -1,-1,0,1,0,0,0,0, 1,-1,0,1,1,0,0,0,
             1, 1,0,1,1,1,0,0,-1, 1,0,1,0,1,0,0};
        constexpr uint32_t indices[]{0,1,2,0,2,3};
        present_geometry=CreateGeometry(vertices,32,4,indices,6);
        return present_vs&&present_ps&&present_geometry;
    }
    bool compose(Texture* front,Texture* back,UINT picture_width,UINT picture_height) {
        if(!front||!back||!back->initialized||!picture_width||!picture_height||picture_width>1920||picture_height>1080||
           !present_vs||!present_ps||!present_geometry)return false;
        const double scale=std::min({1.0,double(front->desc.width)/picture_width,double(front->desc.height)/picture_height});
        const auto w=std::max(1u,UINT(picture_width*scale+0.5)),h=std::max(1u,UINT(picture_height*scale+0.5));
        const UINT px=(front->desc.width-w)/2,py=(front->desc.height-h)/2;
        if(w!=front->desc.width||h!=front->desc.height) {
            const float black[]{0,0,0,1};
            const RECT full{0,0,LONG(front->desc.width),LONG(front->desc.height)};
            // Swapchain image only has COLOR_ATTACHMENT usage, so clear is
            // an attachment clear, not a transfer operation.
            ClearColour(front,black,&full,1);
        }
        Draw r{};r.colour=front;r.textures[0]=back;r.vertexShader=present_vs;r.pixelShader=present_ps;
        r.geometry=present_geometry;r.viewport[0]=float(px);r.viewport[1]=float(py);r.viewport[2]=float(w);r.viewport[3]=float(h);
        r.scissor={LONG(px),LONG(py),LONG(px+w),LONG(py+h)};
        r.samplers[0].address[0]=r.samplers[0].address[1]=ADDRESS_CLAMP;
        r.samplers[0].minLinear=r.samplers[0].magLinear=1;
        r.state.topology=TOPOLOGY_TRIANGLES;r.state.writeMask=15;
        r.state.depthFunc=r.state.stencilFunc=7;r.state.srcColour=r.state.srcAlpha=BLEND_ONE;
        constexpr float white[]{1,1,1,1};r.pixelConstants=white;r.pixelConstantBytes=sizeof(white);
        r.whole=w==front->desc.width&&h==front->desc.height;
        return submit(r);
    }
#endif
public:
    explicit XenosDevice(bool cpu_indices,bool show=false,UINT capture_w=0,UINT capture_h=0)
        :expanded(cpu_indices),display_enabled(show),capture_enabled(capture_w&&capture_h),
         capture_width(capture_w),capture_height(capture_h){}
    bool init() {
        if(x::create_instance(vkGetInstanceProcAddr,display_enabled,instance)!=VK_SUCCESS||
           x::physical_device(vkGetInstanceProcAddr,instance,physical)!=VK_SUCCESS)return false;
        if(display_enabled) {
#ifdef JET2_XENOS_DISPLAY
            if(x::create_display(vkGetInstanceProcAddr,instance,physical,display)!=VK_SUCCESS)return false;
#else
            return false;
#endif
        }
        VkPhysicalDeviceFeatures available{};vkGetPhysicalDeviceFeatures(physical,&available);
        af=available.samplerAnisotropy;wireframe=available.fillModeNonSolid;
        if(x::create_device(vkGetInstanceProcAddr,instance,physical,display.surface,{af,wireframe},v)!=VK_SUCCESS)return false;
        vkGetPhysicalDeviceProperties(physical,&props);vkGetPhysicalDeviceMemoryProperties(physical,&memory);
        VkCommandPoolCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        ci.queueFamilyIndex=v.family;ci.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        if(vkCreateCommandPool(v.handle,&ci,nullptr,&pool)!=VK_SUCCESS)return false;
        VkCommandBufferAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;ai.commandPool=pool;
        ai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ai.commandBufferCount=1;
        if(vkAllocateCommandBuffers(v.handle,&ai,&cmd)!=VK_SUCCESS)return false;
        const std::uint8_t white[]{255,255,255,255};
        const SubData initial{white,4,4};TextureDesc td{};
        blank=CreateTexture(td,&initial);
        if(!blank)return false;
#ifdef JET2_XENOS_DISPLAY
        if(display_enabled&&(!init_swapchain()||!init_compositor()))return false;
#endif
        return true;
    }
    ~XenosDevice() override {
        geometry_cache.clear([this](Geometry* g){Release(g);});
        for(auto& e:pipelines)e.destroy(v.handle);
        for(auto& e:sampler_cache)e.destroy(v.handle);
        for(auto& b:uniform_scratch)b.destroy(v.handle);
        if(capture_front)Release(capture_front);
        if(present_geometry)Release(present_geometry);
        for(auto* shader:shaders){x::destroy_cached_shader(v.handle,shader->cached);delete shader;}
        if(blank)Release(blank);
        for(auto& t:fronts)if(t.view)vkDestroyImageView(v.handle,t.view,nullptr);
        if(acquire_fence)vkDestroyFence(v.handle,acquire_fence,nullptr);
        if(swapchain)vkDestroySwapchainKHR(v.handle,swapchain,nullptr);
        if(pool)vkDestroyCommandPool(v.handle,pool,nullptr);
        if(v.handle)vkDestroyDevice(v.handle,nullptr);
        if(display.surface)vkDestroySurfaceKHR(instance,display.surface,nullptr);
        if(instance)vkDestroyInstance(instance,nullptr);
    }
    const char* Name() override {
        if(capture_enabled)return "Xbox 360 Vulkan4Xenon (offscreen frame capture, no display)";
        return display_enabled?"Xbox 360 Vulkan4Xenon (720p FIFO, synchronous)":"Xbox 360 Vulkan4Xenon (offscreen, synchronous)";
    }
    Texture * CreateTexture(const TextureDesc& desc,const SubData* initial) override {
        // Prima fase fedele: sample singolo, mip già forniti; niente
        // generateMips o render target cube/3D nascosto.
        if(desc.kind==KIND_3D&&desc.levels!=1) {
            std::fprintf(stderr,"JET2 XENOS texture: 3D mip chain unsupported (%u levels)\n",desc.levels);
            return nullptr;
        }
        if(desc.generateMips||desc.samples!=1) {
            std::fprintf(stderr,"JET2 XENOS texture: unsupported generateMips=%u samples=%u\n",
                unsigned(desc.generateMips),desc.samples);
            return nullptr;
        }
        if(desc.target&&(desc.width>1920||desc.height>1080)) {
            std::fprintf(stderr,"JET2 XENOS texture: render target exceeds 1080p (%ux%u)\n",desc.width,desc.height);
            return nullptr;
        }
        if(!desc.width||!desc.height||!desc.depth||!desc.levels||desc.levels>16||
           desc.width>props.limits.maxImageDimension2D||desc.height>props.limits.maxImageDimension2D||
           desc.depth>props.limits.maxImageDimension3D||(desc.target&&(desc.kind!=KIND_2D||desc.levels!=1))||
           (desc.kind!=KIND_3D&&desc.depth!=1)||
           (desc.format==FORMAT_DEPTH&&(!desc.target||initial)))return nullptr;
        auto* t=new(std::nothrow) Texture;if(!t)return nullptr;
        t->desc=desc;t->format=format(desc.format);
        if(t->format==VK_FORMAT_UNDEFINED){delete t;return nullptr;}
        if(desc.format==FORMAT_DEPTH)t->aspect=VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT;
        VkImageCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        ci.format=t->format;ci.imageType=desc.kind==KIND_3D?VK_IMAGE_TYPE_3D:VK_IMAGE_TYPE_2D;
        ci.extent={desc.width,desc.height,desc.depth};ci.mipLevels=desc.levels;
        ci.arrayLayers=desc.kind==KIND_CUBE?6:1;
        ci.flags=desc.kind==KIND_CUBE?VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT:0;
        ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;
        ci.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        if(desc.format==FORMAT_DEPTH) {
            ci.usage|=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
            if(desc.readDepth)ci.usage|=VK_IMAGE_USAGE_SAMPLED_BIT;
        } else {
            ci.usage|=VK_IMAGE_USAGE_SAMPLED_BIT;
            if(desc.target)ci.usage|=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        }
        ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;ci.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        if(vkCreateImage(v.handle,&ci,nullptr,&t->image)!=VK_SUCCESS){Release(t);return nullptr;}
        VkMemoryRequirements req{};vkGetImageMemoryRequirements(v.handle,t->image,&req);
        if(!allocate(req,0,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,t->memory)||
           vkBindImageMemory(v.handle,t->image,t->memory,0)!=VK_SUCCESS){Release(t);return nullptr;}
        VkImageViewCreateInfo vi{};vi.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vi.image=t->image;vi.format=t->format;vi.viewType=desc.kind==KIND_CUBE?VK_IMAGE_VIEW_TYPE_CUBE:
            desc.kind==KIND_3D?VK_IMAGE_VIEW_TYPE_3D:VK_IMAGE_VIEW_TYPE_2D;
        vi.subresourceRange={t->aspect,0,desc.levels,0,ci.arrayLayers};
        if(vkCreateImageView(v.handle,&vi,nullptr,&t->view)!=VK_SUCCESS){Release(t);return nullptr;}
        Buffer source{};std::vector<std::uint8_t> upload;std::vector<VkBufferImageCopy> regions;
        if(initial) {
            const bool bc=desc.format==FORMAT_BC1||desc.format==FORMAT_BC2||desc.format==FORMAT_BC3;
            const unsigned unit=desc.format==FORMAT_BC1||desc.format==FORMAT_FLOAT16?8:bc?16:4;
            for(unsigned face=0;face<ci.arrayLayers;++face)for(unsigned level=0;level<desc.levels;++level) {
                unsigned w=std::max(1u,desc.width>>level),h=std::max(1u,desc.height>>level),z=std::max(1u,desc.depth>>level);
                std::size_t row=std::size_t(bc?(w+3)/4:w)*unit,rows=bc?(h+3)/4:h,slice=0,bytes=0,pitch_extent=0;
                const auto& src=initial[face*desc.levels+level];
                std::size_t source_bytes=0;
                if(!src.data||row>src.rowPitch||!checked_size(src.rowPitch,rows,pitch_extent)||pitch_extent>src.slicePitch||
                   !checked_size(src.slicePitch,z,source_bytes)||!checked_size(row,rows,slice)||!checked_size(slice,z,bytes)||bytes>SIZE_MAX-upload.size()) {Release(t);return nullptr;}
                VkBufferImageCopy copy{};copy.bufferOffset=upload.size();copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,level,face,1};
                copy.imageExtent={w,h,z};regions.push_back(copy);
                auto at=upload.size();upload.resize(at+bytes);
                const auto* p=static_cast<const std::uint8_t*>(src.data);
                for(unsigned layer=0;layer<z;++layer)for(std::size_t y=0;y<rows;++y)
                    std::memcpy(upload.data()+at+layer*slice+y*row,p+std::size_t(layer)*src.slicePitch+y*src.rowPitch,row);
            }
            if(!make_buffer(upload.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,upload.data(),source)){Release(t);return nullptr;}
        }
        bool ok=begin();
        if(ok) {
            barrier(t,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
            if(initial)vkCmdCopyBufferToImage(cmd,source.handle,t->image,VK_IMAGE_LAYOUT_GENERAL,regions.size(),regions.data());
            ok=end();
        }
        source.destroy(v.handle);
        if(!ok){Release(t);return nullptr;}
        t->initialized=initial!=nullptr;return t;
    }
    void Release(Texture* t) override {
        if(!t)return;
        if(t->view)vkDestroyImageView(v.handle,t->view,nullptr);
        if(t->image)vkDestroyImage(v.handle,t->image,nullptr);
        if(t->memory)vkFreeMemory(v.handle,t->memory,nullptr);
        delete t;
    }
    void ClearColour(Texture* t,const float rgba[4],const RECT* rects,UINT count) override {
        if(!t||!rgba||!t->desc.target||t->desc.format==FORMAT_DEPTH)fail("ClearColour");
        if(rects&&count) {
            Targets target{};if(!create_targets(t,nullptr,false,target)||!begin())fail("ClearColour renderpass");
            start_pass(target,t);
            VkClearAttachment a{};a.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;
            std::memcpy(a.clearValue.color.float32,rgba,16);
            for(unsigned i=0;i<count;++i) {
                const auto& r=rects[i];auto l=std::clamp<long>(r.left,0,t->desc.width),top=std::clamp<long>(r.top,0,t->desc.height);
                auto rr=std::clamp<long>(r.right,l,t->desc.width),b=std::clamp<long>(r.bottom,top,t->desc.height);
                if(rr==l||b==top)continue;
                VkClearRect cr{{{int32_t(l),int32_t(top)},{uint32_t(rr-l),uint32_t(b-top)}},0,1};
                vkCmdClearAttachments(cmd,1,&a,1,&cr);
            }
            vkCmdEndRenderPass(cmd);if(!end())fail("ClearColour submit");target.destroy(v.handle);
        } else {
            if(!begin())fail("ClearColour begin");
            VkClearColorValue c{};std::memcpy(c.float32,rgba,16);
            const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            vkCmdClearColorImage(cmd,t->image,VK_IMAGE_LAYOUT_GENERAL,&c,1,&range);
            if(!end())fail("ClearColour submit");
        }
        t->initialized=true;
    }
    void ClearDepth(Texture* t,bool depth,bool stencil,float z,uint8_t s) override {
        if(!depth&&!stencil)return;
        if(!t||t->desc.format!=FORMAT_DEPTH||!begin())fail("ClearDepth");
        VkImageSubresourceRange range{(depth?VkImageAspectFlags(VK_IMAGE_ASPECT_DEPTH_BIT):0)|
            (stencil?VkImageAspectFlags(VK_IMAGE_ASPECT_STENCIL_BIT):0),0,1,0,1};
        VkClearDepthStencilValue c{z,s};vkCmdClearDepthStencilImage(cmd,t->image,VK_IMAGE_LAYOUT_GENERAL,&c,1,&range);
        if(!end())fail("ClearDepth submit");
        t->initialized=true;
    }
    void Copy(Texture* to,Texture* from) override {
        if(!to||!from||to==from||to->format!=from->format||to->desc.width!=from->desc.width||
           to->desc.height!=from->desc.height||to->desc.depth!=1||from->desc.depth!=1||
           to->desc.kind!=KIND_2D||from->desc.kind!=KIND_2D||!from->initialized||!begin())fail("Copy");
        VkImageCopy c{};c.srcSubresource={from->aspect,0,0,1};c.dstSubresource={to->aspect,0,0,1};
        c.extent={from->desc.width,from->desc.height,1};
        vkCmdCopyImage(cmd,from->image,VK_IMAGE_LAYOUT_GENERAL,to->image,VK_IMAGE_LAYOUT_GENERAL,1,&c);
        if(!end())fail("Copy submit");
        to->initialized=true;
    }
    bool Read(Texture* t,std::vector<uint8_t>& pixels,UINT& width,UINT& height) override {
        width=height=0;pixels.clear();
        if(!t||!t->initialized||t->desc.kind!=KIND_2D||
           t->desc.format!=FORMAT_BGRA8)return false;
        std::size_t area=0,bytes=0;
        if(!checked_size(t->desc.width,t->desc.height,area)||!checked_size(area,4,bytes))return false;
        Buffer dest{};if(!make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,nullptr,dest))return false;
        bool ok=begin();
        if(ok) {
            VkBufferImageCopy c{};c.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            c.imageExtent={t->desc.width,t->desc.height,1};
            vkCmdCopyImageToBuffer(cmd,t->image,VK_IMAGE_LAYOUT_GENERAL,dest.handle,1,&c);ok=end();
        }
        void* p=nullptr;
        if(ok)ok=vkMapMemory(v.handle,dest.memory,0,bytes,0,&p)==VK_SUCCESS;
        if(ok) {
            VkMappedMemoryRange r{};r.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;r.memory=dest.memory;r.size=VK_WHOLE_SIZE;
            ok=vkInvalidateMappedMemoryRanges(v.handle,1,&r)==VK_SUCCESS;
        }
        if(ok) {
            width=t->desc.width;height=t->desc.height;
            auto* data=static_cast<std::uint8_t*>(p);pixels.assign(data,data+bytes);
        }
        if(p)vkUnmapMemory(v.handle,dest.memory);
        dest.destroy(v.handle);return ok;
    }
    bool ShaderCached(Stage stage,const std::string& source) override {
        return x::find_cached_shader(stage,source.data(),source.size())!=nullptr;
    }
    Shader* CreateShader(Stage stage,const std::string& source,uint16_t attributes) override {
        auto* shader=new(std::nothrow) Shader;if(!shader)return nullptr;
        shader->attributes=stage==STAGE_VERTEX?attributes:0;
        while(shaderLock.test_and_set(std::memory_order_acquire)) {}
        const auto status=x::create_cached_shader(v.handle,stage,source.data(),source.size(),shader->cached);
        if(status==VK_SUCCESS)shaders.push_back(shader);
        shaderLock.clear(std::memory_order_release);
        if(status!=VK_SUCCESS){
            // Identifica shader mancante senza pubblicarne il testo o gli asset.
            std::fprintf(stderr,"JET2 XENOS shader missing: stage=%u attr=%04x fnv=%016llx crc=%08x bytes=%zu\n",
                unsigned(stage),unsigned(attributes),static_cast<unsigned long long>(x::source_hash(source.data(),source.size())),
                unsigned(x::source_crc32(source.data(),source.size())),source.size());
            delete shader;return nullptr;
        }
        return shader;
    }
    std::vector<Shader*> shaders;
    Geometry* CreateGeometry(const float* vertices,UINT stride,UINT vertexCount,const uint32_t* indices,UINT count) override {
        if(!count||!indices||!vertexCount||!stride||!vertices||stride%16)return nullptr;
        auto* g=new(std::nothrow) Geometry;if(!g)return nullptr;
        g->stride=stride;g->native.count=count;g->native.expanded=expanded;
        std::size_t bytes=0;bool ok=false;
        if(expanded) {
            // Le shader baseline non leggono VertexIndex; il percorso
            // metadata specifico sarà verificato prima del draw.
            std::size_t src_bytes=0;x::ExpansionPlan plan{};
            if(checked_size(vertexCount,stride,src_bytes)&&x::plan_expansion(src_bytes,vertexCount,stride,indices,count,0,count,0,false,SIZE_MAX,plan)) {
                std::vector<float> dense(plan.bytes/4);
                ok=x::expand_indexed_vertices(vertices,src_bytes,vertexCount,stride,indices,count,0,count,0,false,dense.data(),plan.bytes,plan)&&
                   make_buffer(plan.bytes,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,dense.data(),g->vertices);
            }
        } else if(checked_size(vertexCount,stride,bytes)&&make_buffer(bytes,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,vertices,g->vertices)) {
            x::IndexInfo index{};
            if(x::index_info(indices,count,vertexCount,index)) {
                g->native.index_type=index.type;
                if(index.type==VK_INDEX_TYPE_UINT16) {
                    std::vector<uint16_t> narrow(count);
                    ok=x::narrow_indices(indices,count,vertexCount,narrow.data(),narrow.size())&&
                       make_buffer(index.bytes,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,narrow.data(),g->indices);
                } else ok=make_buffer(index.bytes,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,indices,g->indices);
            }
        }
        if(!ok){Release(g);return nullptr;}
        g->native.vertices=g->vertices.handle;g->native.indices=g->indices.handle;return g;
    }
    void Release(Geometry* g) override {
        if(!g)return;
        g->vertices.destroy(v.handle);g->indices.destroy(v.handle);delete g;
    }
    bool submit(const Draw& r) {
        if(!r.colour||!r.vertexShader||!r.pixelShader||r.more[0]||r.more[1])return false;
        x::DrawViewport view{};
        if(!x::draw_viewport(r,r.colour->desc.width,r.colour->desc.height,view))return false;
        if(!view.scissor.extent.width||!view.scissor.extent.height||(!r.geometry&&!r.indexCount))return true;
        Geometry* temporary=nullptr;const Geometry* g=r.geometry;
        x::GeometryIdentity identity{};
        if(!g) {
            std::size_t vb=0,ib=0;
            if(!checked_size(r.vertexCount,r.stride,vb)||!checked_size(r.indexCount,sizeof(uint32_t),ib))return false;
            identity={r.vertices,vb,r.indices,ib,r.stride};
            g=geometry_cache.find(identity);
            if(!g){temporary=CreateGeometry(r.vertices,r.stride,r.vertexCount,r.indices,r.indexCount);g=temporary;}
        }
        if(!g)return false;
        if(g->native.expanded&&(!r.vertexShader->cached.entry||reads_vertex_index(*r.vertexShader->cached.entry))) {
            Release(temporary);return false;
        }

        Targets target{};PipelineEntry* pipeline=nullptr;VkSampler samplers[4]{};x::MaterialBindings material{};
        bool ok=create_targets(r.colour,r.depth,r.whole,target);
        if(ok){pipeline=pipeline_for(r,target,g->stride);ok=pipeline!=nullptr;}
        if(ok) {
            const void* constants[]{r.vertexConstants,r.pixelConstants};
            const UINT sizes[]{r.vertexConstantBytes,r.pixelConstantBytes};
            for(unsigned i=0;i<2&&ok;++i)if(pipeline->pipe.material.stages[i]) {
                ok=reuse_uniform(i,constants[i],sizes[i]);
                material.uniform[i]={uniform_scratch[i].handle,0,sizes[i]};
            }
            for(unsigned i=0;i<4;++i)if(r.textures[i])lastSamplers[i]=r.samplers[i];
            for(unsigned i=0;i<4&&ok;++i)if(pipeline->pipe.material.stages[i+2]) {
                const auto sampler=pipeline->pipe.material.sampler_for_texture[i];auto* tex=r.textures[i]?r.textures[i]:blank;
                if(sampler>=4||!tex||!tex->initialized||tex==r.colour||tex==r.depth){ok=false;break;}
                material.views[i]=tex->view;material.layouts[i]=VK_IMAGE_LAYOUT_GENERAL;
                if(!samplers[sampler]) {

                    samplers[sampler]=sampler_for(lastSamplers[sampler]);ok=samplers[sampler]!=VK_NULL_HANDLE;
                    material.samplers[sampler]=samplers[sampler];
                }
            }
        }

        // Ogni binding richiesto viene riscritto; nessuna texture/sampler
        // stale del precedente draw può essere usata. Queue sincrona.
        if(ok)ok=x::update_material(v.handle,pipeline->set,pipeline->pipe.material,material);
        if(ok)ok=begin();
        if(ok) {
            start_pass(target,r.colour);
            ok=x::record_draw(cmd,r,pipeline->pipe,pipeline->set,g->native,r.colour->desc.width,r.colour->desc.height);
            vkCmdEndRenderPass(cmd);
            const bool submitted=end();ok=ok&&submitted;
        }
        if(ok){r.colour->initialized=true;if(r.depth)r.depth->initialized=true;}
        target.destroy(v.handle);
        // Il submit attende la queue: una geometria posseduta dalla cache
        // non è più in-flight quando viene ammessa/evictata. La cache non usa
        // indirizzi del gioco né presume che il buffer sorgente sia immutabile.
        if(ok&&temporary) {
            // Accounting conservativo: riserva un'unità WC di 64 KiB per
            // allocazione, anche quando il layer condivide pagine piccole.
            auto rounded=[](VkDeviceSize n){return (n+65535u)&~VkDeviceSize(65535u);};
            const auto allocated=rounded(temporary->vertices.allocation_bytes)+rounded(temporary->indices.allocation_bytes);
            if(geometry_cache.retain(identity,temporary,allocated,[this](Geometry* old){Release(old);}))temporary=nullptr;
        }
        Release(temporary);
        return ok;
    }
    void Submit(const Draw& r) override {
        const bool ok=submit(r);
        if(Jet2TitleVisualTraceEnabled&&Jet2TitleVisualTraceEnabled())
            std::fprintf(stderr,"JET2_TITLE_TRACE GPU submit=%d target=%ux%u tex0=%d init=%d tex0_format=%u tex0_extent=%ux%u vbytes=%u pbytes=%u\n",int(ok),
                r.colour?r.colour->desc.width:0,r.colour?r.colour->desc.height:0,int(r.textures[0]!=nullptr),int(r.textures[0]&&r.textures[0]->initialized),r.textures[0]?unsigned(r.textures[0]->format):0,
                r.textures[0]?r.textures[0]->desc.width:0,r.textures[0]?r.textures[0]->desc.height:0,r.vertexConstantBytes,r.pixelConstantBytes);
        if(!ok)fail("Submit unsupported or failed");
    }
    UINT Samples(UINT) override {return 1;}
    bool reuse_stats(XenosReuseStats& out) const {
        out=reuse;out.pipeline_entries=out.sampler_entries=0;out.uniform_retained_bytes=0;
        for(const auto& e:pipelines)if(e.pipe.handle)++out.pipeline_entries;
        for(const auto& e:sampler_cache)if(e.handle)++out.sampler_entries;
        for(const auto& b:uniform_scratch)out.uniform_retained_bytes+=b.bytes;
        out.geometry_hits=geometry_cache.hits;out.geometry_misses=geometry_cache.misses;
        out.geometry_evictions=geometry_cache.evictions;out.geometry_entries=geometry_cache.count;
        out.geometry_retained_bytes=geometry_cache.bytes;
        return true;
    }
    bool present_counters(XenosPresentCounters& out) {
        out={};
#ifdef JET2_XENOS_DISPLAY
        if(!display_enabled||!swapchain)return false;
        uint32_t counters[5]{};jet2_xenos_native_present_counters(counters);
        out={counters[0],counters[1],counters[2],counters[3],counters[4]};
        return true;
#else
        return false;
#endif
    }
    bool wait_vblank(std::uint32_t previous,std::uint32_t timeout_ms,XenosPresentCounters& out) {
#ifdef JET2_XENOS_DISPLAY
        if(!display_enabled||!swapchain){out={};return false;}
        auto poll=[this](XenosPresentCounters& c){return present_counters(c);};
        auto pause=[](){return jet2_xenos_native_sleep_one_ms()!=0;};
        auto clock=[](std::uint64_t& ms) {
            timespec t{};
            if(clock_gettime(CLOCK_MONOTONIC,&t)!=0||t.tv_sec<0||t.tv_nsec<0||t.tv_nsec>=1000000000)return false;
            ms=std::uint64_t(t.tv_sec)*1000+std::uint64_t(t.tv_nsec)/1000000;return true;
        };
        return x::wait_real_vblank(previous,timeout_ms,out,poll,pause,clock);
#else
        (void)previous;(void)timeout_ms;out={};return false;
#endif
    }
    bool scale_copy(Texture* to,UINT dw,UINT dh,Texture* from,UINT sw,UINT sh) {
#ifdef JET2_XENOS_DISPLAY
        if(!to||!from||to==from||!from->initialized||!dw||!dh||!sw||!sh||
           dw>1920||dh>1080||sw>1920||sh>1080||
           to->desc.width!=dw||to->desc.height!=dh||from->desc.width!=sw||from->desc.height!=sh)return false;
        if(!present_geometry&&!init_compositor())return false;
        const unsigned n=std::clamp(std::max((sw+dw-1)/dw,(sh+dh-1)/dh),1u,4u);
        if(!scale_ps[n-1]) {
            const char* sources[]{jet2_scale_ps1,jet2_scale_ps2,jet2_scale_ps3,jet2_scale_ps4};
            const std::size_t sizes[]{sizeof(jet2_scale_ps1),sizeof(jet2_scale_ps2),sizeof(jet2_scale_ps3),sizeof(jet2_scale_ps4)};
            scale_ps[n-1]=CreateShader(STAGE_PIXEL,std::string(sources[n-1],sizes[n-1]),0);
        }
        if(!scale_ps[n-1])return false;
        const float k[]{sw>dw?1.0f/dw:0,sh>dh?1.0f/dh:0,float(n),0};
        Draw r{};r.colour=to;r.textures[0]=from;r.vertexShader=present_vs;r.pixelShader=scale_ps[n-1];
        r.geometry=present_geometry;r.viewport[2]=float(dw);r.viewport[3]=float(dh);
        r.scissor={0,0,LONG(dw),LONG(dh)};
        r.samplers[0].address[0]=r.samplers[0].address[1]=ADDRESS_CLAMP;
        r.samplers[0].minLinear=r.samplers[0].magLinear=1;
        r.state.topology=TOPOLOGY_TRIANGLES;r.state.writeMask=15;
        r.state.depthFunc=r.state.stencilFunc=7;r.state.srcColour=r.state.srcAlpha=BLEND_ONE;
        r.pixelConstants=k;r.pixelConstantBytes=sizeof(k);r.whole=true;
        return submit(r);
#else
        (void)to;(void)dw;(void)dh;(void)from;(void)sw;(void)sh;return false;
#endif
    }
    bool compose_probe(Texture* front,Texture* back,UINT w,UINT h) {
#ifdef JET2_XENOS_DISPLAY
        if(display_enabled)return false;
        if(!present_geometry&&!init_compositor())return false;
        return compose(front,back,w,h);
#else
        (void)front;(void)back;(void)w;(void)h;return false;
#endif
    }
    std::uint64_t capture_frame() const {
        return capture_enabled&&capture_valid&&!capture_pending?capture_serial:0;
    }
    bool read_capture(std::uint64_t serial,std::vector<uint8_t>& pixels,UINT& w,UINT& h) {
        w=h=0;pixels.clear();
        // Non leggere una cattura già sovrascritta o non ancora conclusa.
        return serial&&serial==capture_frame()&&Read(capture_front,pixels,w,h);
    }
    void EndFrame(Texture* back,UINT w,UINT h) override {
#ifdef JET2_XENOS_DISPLAY
        if(capture_enabled) {
            if(capture_pending||!back||!w||!h||w>1920||h>1080)fail("capture EndFrame state");
            x::FitExtent fitted{};
            if(!x::fit_display_extent(w,h,capture_width,capture_height,fitted))fail("capture picture size");
            if(!present_geometry&&!init_compositor())fail("capture compositor");
            if(!capture_front) {
                TextureDesc desc{};desc.width=capture_width;desc.height=capture_height;desc.target=true;
                capture_front=CreateTexture(desc,nullptr);
            }
            capture_valid=false;
            if(!capture_front||!compose(capture_front,back,fitted.width,fitted.height))fail("capture compose");
            capture_pending=true;
            return;
        }
        if(!display_enabled||!swapchain||acquired)fail("EndFrame: display not ready");
        x::FitExtent fitted{};
        if(!x::fit_display_extent(w,h,display.extent.width,display.extent.height,fitted))fail("EndFrame picture size");
        if(vkResetFences(v.handle,1,&acquire_fence)!=VK_SUCCESS)fail("acquire fence reset");
        auto r=vkAcquireNextImageKHR(v.handle,swapchain,UINT64_C(5000000000),VK_NULL_HANDLE,acquire_fence,&current_front);
        if((r!=VK_SUCCESS&&r!=VK_SUBOPTIMAL_KHR)||current_front>=fronts.size()||
           vkWaitForFences(v.handle,1,&acquire_fence,VK_TRUE,UINT64_C(5000000000))!=VK_SUCCESS)fail("acquire");
        acquired=true;auto& front=fronts[current_front];front.initialized=false;
        if(!begin())fail("front layout begin");
        barrier(&front,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
        if(!end()||!compose(&front,back,fitted.width,fitted.height)||!begin())fail("compose");
        barrier(&front,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        if(!end())fail("present transition");
#else
        (void)back;(void)w;(void)h;fail("EndFrame: offscreen only");
#endif
    }
    void Present() override {
        if(capture_enabled) {
            // EndFrame ha realmente completato il compositing e fence/queue
            // prima di tornare. Nessuna chiamata WSI e nessun vblank fittizio.
            if(!capture_pending)return;
            if(capture_serial==UINT64_MAX)fail("capture serial exhausted");
            ++capture_serial;capture_pending=false;capture_valid=true;
            return;
        }
        if(!display_enabled||!swapchain)fail("Present: offscreen only");
        if(!acquired)return; // Nessun EndFrame pending, come Device desktop.
        VkPresentInfoKHR p{};p.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;p.swapchainCount=1;
        p.pSwapchains=&swapchain;p.pImageIndices=&current_front;
        if(vkQueuePresentKHR(v.queue,&p)!=VK_SUCCESS)fail("Present");
        acquired=false;
    }
    void SetVSync(bool on) override {
        if(!display_enabled&&on)fail("VSync: offscreen only");
        // Il layer espone soltanto FIFO: il refresh fisico resta sincronizzato.
        if(display_enabled&&!on)std::puts("XENON DISPLAY: FIFO only, VSync cannot be disabled");
    }
    void Resize(UINT width,UINT height) override {
        if(capture_enabled) {
            if(capture_pending||!width||!height||width>1920||height>1080)fail("capture Resize state");
            if(width!=capture_width||height!=capture_height) {
                Release(capture_front);capture_front=nullptr;capture_valid=false;
                capture_width=width;capture_height=height;
            }
            return;
        }
        if(!display_enabled||!width||!height||width>1920||height>1080)fail("Resize unsupported");
        // L'output fisico rimane 1280x720; il gioco ricrea i target entro
        // la risoluzione massima, EndFrame conserva rapporto e fa fit allo scanout.
    }
};
}
bool XenosReadReuseStats(Device* device,XenosReuseStats& out) {
    out={};return device&&static_cast<XenosDevice*>(device)->reuse_stats(out);
}
bool XenosReadPresentCounters(Device* device,XenosPresentCounters& out) {
    out={};return device&&static_cast<XenosDevice*>(device)->present_counters(out);
}
bool XenosWaitVBlank(Device* device,std::uint32_t previous,std::uint32_t timeout_ms,XenosPresentCounters& out) {
    out={};return device&&static_cast<XenosDevice*>(device)->wait_vblank(previous,timeout_ms,out);
}
bool XenosScaledCopy(Device* device,Texture* to,UINT dw,UINT dh,Texture* from,UINT sw,UINT sh) {
    return device&&static_cast<XenosDevice*>(device)->scale_copy(to,dw,dh,from,sw,sh);
}
bool XenosComposeOffscreenProbe(Device* device,Texture* front,Texture* back,UINT w,UINT h) {
    // Solo per Device creato dalla factory XenosOffscreen, test del
    // compositore identico a EndFrame ma senza un finto present.
    return device&&static_cast<XenosDevice*>(device)->compose_probe(front,back,w,h);
}
Device* CreateXenosDisplay(bool cpu_indices) {
#ifdef JET2_XENOS_DISPLAY
    auto* out=new(std::nothrow) XenosDevice(cpu_indices,true);
    if(out&&!out->init()){delete out;out=nullptr;}
    return out;
#else
    (void)cpu_indices;return nullptr;
#endif
}
Device* CreateXenosOffscreenCapture(bool cpu_indices,UINT width,UINT height) {
#ifdef JET2_XENOS_DISPLAY
    if(!width||!height||width>1920||height>1080)return nullptr;
    auto* out=new(std::nothrow) XenosDevice(cpu_indices,false,width,height);
    if(out&&!out->init()){delete out;out=nullptr;}
    return out;
#else
    (void)cpu_indices;(void)width;(void)height;return nullptr;
#endif
}
std::uint64_t XenosCaptureFrame(Device* device) {
    return device?static_cast<XenosDevice*>(device)->capture_frame():0;
}
bool XenosReadCapturedFrame(Device* device,std::uint64_t serial,std::vector<uint8_t>& pixels,UINT& w,UINT& h) {
    if(!device){pixels.clear();w=h=0;return false;}
    return static_cast<XenosDevice*>(device)->read_capture(serial,pixels,w,h);
}
Device* CreateXenosOffscreen(bool cpu_indices) {
    auto* out=new(std::nothrow) XenosDevice(cpu_indices);
    if(out&&!out->init()){delete out;out=nullptr;}
    return out;
}
}
