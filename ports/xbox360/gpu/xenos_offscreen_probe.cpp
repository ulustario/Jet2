// Prova reale Vulkan4Xenon (no SDL, no surface/swapchain, no asset o shader).
#include "xenos_device.hpp"
#ifdef JET2_XENOS_GEOMETRY_PROBE
#include "xenos_indexed_scene.hpp"
#endif
#ifdef JET2_XENOS_TEXTURE_PROBE
#include "xenos_texture.hpp"
#endif
#ifdef JET2_XENOS_TRIANGLE_PROBE
#include "xenos_triangle.hpp"
#include "triangle_pixels.hpp"
#endif
#include "xsdk/log.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdio>

namespace {
using namespace jet2::xbox360::graphics;
constexpr std::uint32_t side=64;
constexpr VkDeviceSize frame_bytes=side*side*4;
#ifdef JET2_XENOS_INDEX_DIAG
constexpr VkDeviceSize buffer_bytes=13*frame_bytes;
#elif defined(JET2_XENOS_GEOMETRY_DIAG)
constexpr VkDeviceSize buffer_bytes=7*frame_bytes;
#elif defined(JET2_XENOS_TEXTURE_PROBE)
constexpr VkDeviceSize buffer_bytes=texture_count*frame_bytes;
#else
constexpr VkDeviceSize buffer_bytes=2*frame_bytes;
#endif
constexpr auto format=VK_FORMAT_B8G8R8A8_UNORM;
struct Resources {
    VkInstance instance=VK_NULL_HANDLE;
    Device device{};
    VkImage image=VK_NULL_HANDLE;
    VkDeviceMemory image_memory=VK_NULL_HANDLE;
    VkImageView view=VK_NULL_HANDLE;
    VkBuffer buffer=VK_NULL_HANDLE;
    VkDeviceMemory buffer_memory=VK_NULL_HANDLE;
    VkRenderPass pass=VK_NULL_HANDLE;
    VkFramebuffer framebuffer=VK_NULL_HANDLE;
    VkCommandPool pool=VK_NULL_HANDLE;
    VkCommandBuffer cmd=VK_NULL_HANDLE;
    VkFence fence=VK_NULL_HANDLE;
    bool submission_uncertain=false;
#ifdef JET2_XENOS_GEOMETRY_PROBE
    IndexedScene scene{};
#endif
#ifdef JET2_XENOS_TEXTURE_PROBE
    TexturePipeline textures{};
#endif
#ifdef JET2_XENOS_TRIANGLE_PROBE
    TrianglePipeline triangle{};
#endif

    ~Resources() {
        const VkDevice d=device.handle;
        // Non liberare risorse con comandi ancora in volo; il probe isolato
        // termina in errore se neppure l'attesa idle limitata dal layer riesce.
        if (d && submission_uncertain && vkDeviceWaitIdle(d)!=VK_SUCCESS) {
            xsdk_log_write("XENON_GPU FAIL: device non idle; risorse ancora in uso");
            return;
        }
        if (d) {
            if (fence) vkDestroyFence(d,fence,nullptr);
            if (pool) vkDestroyCommandPool(d,pool,nullptr);

#ifdef JET2_XENOS_TRIANGLE_PROBE
            triangle.destroy(d);
#endif

#ifdef JET2_XENOS_TEXTURE_PROBE
            textures.destroy(d);
#endif
            if (framebuffer) vkDestroyFramebuffer(d,framebuffer,nullptr);
#ifdef JET2_XENOS_GEOMETRY_PROBE
            scene.destroy(d);
#endif
            if (pass) vkDestroyRenderPass(d,pass,nullptr);
            if (buffer) vkDestroyBuffer(d,buffer,nullptr);
            if (buffer_memory) vkFreeMemory(d,buffer_memory,nullptr);
            if (view) vkDestroyImageView(d,view,nullptr);
            if (image) vkDestroyImage(d,image,nullptr);
            if (image_memory) vkFreeMemory(d,image_memory,nullptr);
            vkDestroyDevice(d,nullptr);
        }
        if (instance) vkDestroyInstance(instance,nullptr);
    }
};
bool ok(const char* operation, VkResult r) {
    if (r==VK_SUCCESS) return true;
    xsdk_log_write("XENON_GPU FAIL: %s (%d)",operation,static_cast<int>(r));
    return false;
}
bool make_resources(Resources& s, VkPhysicalDevice physical) {
    const auto d=s.device.handle;
    VkPhysicalDeviceMemoryProperties memories{};
    vkGetPhysicalDeviceMemoryProperties(physical,&memories);
    VkFormatProperties props{};
    vkGetPhysicalDeviceFormatProperties(physical,format,&props);
    if (!(props.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT)) {
        xsdk_log_write("XENON_GPU FAIL: BGRA8 attachment non supportato");
        return false;
    }
    VkImageCreateInfo image{};
    image.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    image.imageType=VK_IMAGE_TYPE_2D;
    image.format=format;
    image.extent={side,side,1};
    image.mipLevels=1;
    image.arrayLayers=1;
    image.samples=VK_SAMPLE_COUNT_1_BIT;
    image.tiling=VK_IMAGE_TILING_OPTIMAL;
    image.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    image.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    image.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    if (!ok("create image",vkCreateImage(d,&image,nullptr,&s.image))) return false;
    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(d,s.image,&req);
    auto type=memory_type(memories,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type==UINT32_MAX) {
        xsdk_log_write("XENON_GPU FAIL: tipo memoria immagine");
        return false;
    }
    VkMemoryAllocateInfo alloc{};
    alloc.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc.allocationSize=req.size;
    alloc.memoryTypeIndex=type;
    if (!ok("alloc image",vkAllocateMemory(d,&alloc,nullptr,&s.image_memory)) ||
        !ok("bind image",vkBindImageMemory(d,s.image,s.image_memory,0))) return false;
    VkImageViewCreateInfo view{};
    view.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    view.image=s.image;
    view.viewType=VK_IMAGE_VIEW_TYPE_2D;
    view.format=format;
    view.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    if (!ok("create view",vkCreateImageView(d,&view,nullptr,&s.view))) return false;
    VkBufferCreateInfo buffer{};
    buffer.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    buffer.size=buffer_bytes;
    buffer.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    buffer.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    if (!ok("create readback",vkCreateBuffer(d,&buffer,nullptr,&s.buffer))) return false;
    vkGetBufferMemoryRequirements(d,s.buffer,&req);
    type=memory_type(memories,req.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    if (type==UINT32_MAX) {
        xsdk_log_write("XENON_GPU FAIL: tipo memoria readback");
        return false;
    }
    alloc.allocationSize=req.size;
    alloc.memoryTypeIndex=type;
    if (!ok("alloc readback",vkAllocateMemory(d,&alloc,nullptr,&s.buffer_memory)) ||
        !ok("bind readback",vkBindBufferMemory(d,s.buffer,s.buffer_memory,0))) return false;
    void* initial=nullptr;
    if (!ok("map readback initial",vkMapMemory(d,s.buffer_memory,0,buffer_bytes,0,&initial))) return false;
    if (!initial) {
        xsdk_log_write("XENON_GPU FAIL: map nullo");
        return false;
    }
    std::memset(initial,0xA5,buffer_bytes);
    vkUnmapMemory(d,s.buffer_memory);

    VkAttachmentDescription attachment{};
    attachment.format=format;
    attachment.samples=VK_SAMPLE_COUNT_1_BIT;
    attachment.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachment.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
    attachment.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachment.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachment.initialLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    attachment.finalLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    VkAttachmentReference color{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount=1;
    subpass.pColorAttachments=&color;
#ifdef JET2_XENOS_GEOMETRY_PROBE
    if(!ok("D24S8 depth attachment",create_depth(d,physical,{side,side},s.scene)))return false;
    VkAttachmentDescription attachments[2]{attachment,{}};
    attachments[1].format=VK_FORMAT_D24_UNORM_S8_UINT;
    attachments[1].samples=VK_SAMPLE_COUNT_1_BIT;
    attachments[1].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[1].storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[1].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[1].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference depth_ref{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    subpass.pDepthStencilAttachment=&depth_ref;
#endif
    VkSubpassDependency dependency{};
    dependency.srcSubpass=0;
    dependency.dstSubpass=VK_SUBPASS_EXTERNAL;
    dependency.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT;
    dependency.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependency.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
    VkRenderPassCreateInfo pass{};
    pass.sType=VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    pass.attachmentCount=1;
    pass.pAttachments=&attachment;
#ifdef JET2_XENOS_GEOMETRY_PROBE
    pass.attachmentCount=2;pass.pAttachments=attachments;
#endif
    pass.subpassCount=1;
    pass.pSubpasses=&subpass;
    pass.dependencyCount=1;
    pass.pDependencies=&dependency;
    if (!ok("render pass",vkCreateRenderPass(d,&pass,nullptr,&s.pass))) return false;
    VkFramebufferCreateInfo fb{};
    fb.sType=VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fb.renderPass=s.pass;
    fb.attachmentCount=1;
    fb.pAttachments=&s.view;
#ifdef JET2_XENOS_GEOMETRY_PROBE
    VkImageView views[]{s.view,s.scene.depth_view};
    fb.attachmentCount=2;fb.pAttachments=views;
#endif
    fb.width=side;
    fb.height=side;
    fb.layers=1;
    if (!ok("framebuffer",vkCreateFramebuffer(d,&fb,nullptr,&s.framebuffer))) return false;
#ifdef JET2_XENOS_TRIANGLE_PROBE
    if (!ok("triangle pipeline and vertex buffer",create_triangle(d,physical,s.pass,{side,side},s.triangle))) return false;
    xsdk_log_write("XENON_SHADER PASS: two shader modules and graphics pipeline");
#endif
#ifdef JET2_XENOS_TEXTURE_PROBE
    for(unsigned i=0;i<texture_count;++i) {
        if(!ok(texture_names[i],check_texture_format(physical,native_texture_formats[i]))) return false;
        xsdk_log_write("XENON_TEXTURE format supported: %s",texture_names[i]);
    }
    if(!ok("texture pipeline, images and descriptors",create_textures(d,physical,s.pass,{side,side},s.textures)))return false;
    xsdk_log_write("XENON_TEXTURE PASS: native textures and sampler descriptors");
#ifdef JET2_XENOS_HLSL_PROBE
    const auto counts=v4x_shader_counts();
    xsdk_log_write("XENON_HLSL shaders: compiled=%u read=%u",counts.compiled,counts.read);
    if(counts.compiled+counts.read<2){
        xsdk_log_write("XENON_HLSL FAIL: shader compiler/cache not exercised");return false;
    }
#endif
#endif
#ifdef JET2_XENOS_GEOMETRY_PROBE
    if(!ok("indexed depth/blend pipelines",create_scene(d,physical,s.pass,{side,side},s.scene)))return false;
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
    xsdk_log_write("XENON_EXPANDED PASS: expanded native vertex stream and D24S8 opaque/transparent pipelines");
    xsdk_log_write("XENON_EXPANDED stream: 16 unique vertices=512 bytes, 24 draw vertices=768 bytes");
#else
    xsdk_log_write("XENON_GEOMETRY PASS: D24S8, indexed buffers, opaque and transparent pipelines");
#endif
#endif
    VkCommandPoolCreateInfo pool{};
    pool.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.queueFamilyIndex=s.device.family;
    if (!ok("command pool",vkCreateCommandPool(d,&pool,nullptr,&s.pool))) return false;
    VkCommandBufferAllocateInfo ca{};
    ca.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ca.commandPool=s.pool;
    ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ca.commandBufferCount=1;
    if (!ok("allocate commands",vkAllocateCommandBuffers(d,&ca,&s.cmd))) return false;
    VkFenceCreateInfo fence{};
    fence.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    return ok("fence",vkCreateFence(d,&fence,nullptr,&s.fence));
}
void prepare_attachment(const Resources& s, bool previous) {
    VkImageMemoryBarrier barrier{};
    barrier.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask=previous?VK_ACCESS_TRANSFER_READ_BIT:0;
    barrier.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.oldLayout=previous?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    barrier.image=s.image;
    barrier.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    vkCmdPipelineBarrier(s.cmd,previous?VK_PIPELINE_STAGE_TRANSFER_BIT:VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,0,0,nullptr,0,nullptr,1,&barrier);
}
void record_clear(const Resources& s, unsigned frame, float red, float green, float blue) {
    prepare_attachment(s,frame!=0);
    VkClearValue clear{};
    clear.color.float32[0]=red;
    clear.color.float32[1]=green;
    clear.color.float32[2]=blue;
    clear.color.float32[3]=1.0f;
    VkRenderPassBeginInfo pass{};
    pass.sType=VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    pass.renderPass=s.pass;
    pass.framebuffer=s.framebuffer;
    pass.renderArea={{0,0},{side,side}};
    pass.clearValueCount=1;
    pass.pClearValues=&clear;
#ifdef JET2_XENOS_GEOMETRY_PROBE
    VkClearValue clears[2]{clear,{}};
    clears[1].depthStencil={1,0};
#ifdef JET2_XENOS_GEOMETRY_DIAG
    if(frame==5)clears[1].depthStencil.depth=0.75f;
#endif
    pass.clearValueCount=2;pass.pClearValues=clears;
#endif
    vkCmdBeginRenderPass(s.cmd,&pass,VK_SUBPASS_CONTENTS_INLINE);
#ifdef JET2_XENOS_TRIANGLE_PROBE
    if (frame==0) draw_triangle(s.cmd,s.triangle);
#endif
#ifdef JET2_XENOS_TEXTURE_PROBE
    draw_texture(s.cmd,s.textures,frame);
#endif
#ifdef JET2_XENOS_GEOMETRY_PROBE
    if(frame==0)draw_indexed_scene(s.cmd,s.scene);
#ifdef JET2_XENOS_GEOMETRY_DIAG
    if(frame==5)draw_indexed_scene(s.cmd,s.scene);
    if(frame>=2&&frame<=4)diagnostic_geometry(s.cmd,s.scene,frame-2);
    if(frame==6)diagnostic_geometry(s.cmd,s.scene,3);
#ifdef JET2_XENOS_INDEX_DIAG
    if(frame>=7)diagnostic_index_format(s.cmd,s.scene,frame-7);
#endif
#endif
#endif
    vkCmdEndRenderPass(s.cmd);
    VkBufferImageCopy copy{};
    copy.bufferOffset=frame*frame_bytes;
    copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
    copy.imageExtent={side,side,1};
    vkCmdCopyImageToBuffer(s.cmd,s.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,s.buffer,1,&copy);
}
bool render(Resources& s) {
    VkCommandBufferBeginInfo begin{};
    begin.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (!ok("begin commands",vkBeginCommandBuffer(s.cmd,&begin))) return false;
#ifdef JET2_XENOS_TEXTURE_PROBE
    record_texture_upload(s.cmd,s.textures);
    for(unsigned f=0;f<texture_count;++f) record_clear(s,f,0,0,0);
#else
    // Due resolve reali con colori differenti. Non è vkCmdClearColorImage (CPU).
#if defined(JET2_XENOS_TRIANGLE_PROBE)||defined(JET2_XENOS_GEOMETRY_PROBE)
    record_clear(s,0,0,0,0); // fondo nero con geometria
#else
    record_clear(s,0,1,0,0); // rosso: BGRA 00 00 FF FF
#endif
    record_clear(s,1,0,1,1); // ciano: BGRA FF FF 00 FF
#ifdef JET2_XENOS_GEOMETRY_DIAG
    for(unsigned f=2;f<7;++f)record_clear(s,f,0,0,0);
#ifdef JET2_XENOS_INDEX_DIAG
    for(unsigned f=7;f<13;++f)record_clear(s,f,0,0,0);
#endif
#endif
#endif
    VkBufferMemoryBarrier barrier{};
    barrier.sType=VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
    barrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer=s.buffer;
    barrier.offset=0;
    barrier.size=buffer_bytes;
    vkCmdPipelineBarrier(s.cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
        0,0,nullptr,1,&barrier,0,nullptr);
    if (!ok("end commands",vkEndCommandBuffer(s.cmd))) return false;
    VkSubmitInfo submit{};
    submit.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.commandBufferCount=1;
    submit.pCommandBuffers=&s.cmd;
    s.submission_uncertain=true;
    if (!ok("queue submit",vkQueueSubmit(s.device.queue,1,&submit,s.fence))) return false;
    if (!ok("fence",vkWaitForFences(s.device.handle,1,&s.fence,VK_TRUE,UINT64_C(1000000000)))) return false;
    s.submission_uncertain=false;
    return true;
}
bool verify(Resources& s) {
    void* mapped=nullptr;
    if (!ok("map readback",vkMapMemory(s.device.handle,s.buffer_memory,0,buffer_bytes,0,&mapped))) return false;
    const auto* bytes=static_cast<const std::uint8_t*>(mapped);
#ifdef JET2_XENOS_TEXTURE_PROBE
    if(!bytes)return false;
    unsigned mismatches=0;
    for(unsigned f=0;f<texture_count;++f) {
#ifdef JET2_XENOS_HLSL_PROBE
        const auto v=check_texture(f,bytes+f*frame_bytes,frame_bytes,true);
#else
        const auto v=check_texture(f,bytes+f*frame_bytes,frame_bytes);
#endif
        mismatches+=v.errors;
        xsdk_log_write("XENON_TEXTURE %s: inside=%u outside=%u errors=%u",
            texture_names[f],v.interior,v.exterior,v.errors);
    }
    // Conserva sia RGB visualizzabile sia BGRA grezzo per verificare alpha.
#ifdef JET2_XENOS_HLSL_PROBE
    FILE* ppm=std::fopen("game:\\jet2_hlsl_readback.ppm","wb");
#else
    FILE* ppm=std::fopen("game:\\jet2_texture_readback.ppm","wb");
#endif
    bool written=false;
    if(ppm) {
        written=std::fprintf(ppm,"P6\n256 64\n255\n")>0;
        std::uint8_t row[side*texture_count*3]{};
        for(unsigned y=0;y<side;++y) {
            for(unsigned f=0;f<texture_count;++f)for(unsigned x=0;x<side;++x) {
                const auto* p=bytes+f*frame_bytes+(y*side+x)*4;
                auto* rgb=row+(f*side+x)*3;
                rgb[0]=p[2];rgb[1]=p[1];rgb[2]=p[0];
            }
            if(std::fwrite(row,1,sizeof(row),ppm)!=sizeof(row))written=false;
        }
        if(std::fclose(ppm)!=0)written=false;
    }
#ifdef JET2_XENOS_HLSL_PROBE
    xsdk_log_write(written?"XENON_HLSL IMAGE: jet2_hlsl_readback.ppm":"XENON_HLSL IMAGE FAIL");
#else
    xsdk_log_write(written?"XENON_TEXTURE IMAGE: jet2_texture_readback.ppm":"XENON_TEXTURE IMAGE FAIL");
#endif
#ifdef JET2_XENOS_HLSL_PROBE
    FILE* raw=std::fopen("game:\\jet2_hlsl_readback.bgra","wb");
#else
    FILE* raw=std::fopen("game:\\jet2_texture_readback.bgra","wb");
#endif
    written=false;
    if(raw) {
        written=std::fwrite(bytes,1,buffer_bytes,raw)==buffer_bytes;
        if(std::fclose(raw)!=0)written=false;
    }
#ifdef JET2_XENOS_HLSL_PROBE
    xsdk_log_write(written?"XENON_HLSL RAW: jet2_hlsl_readback.bgra":"XENON_HLSL RAW FAIL");
#else
    xsdk_log_write(written?"XENON_TEXTURE RAW: jet2_texture_readback.bgra":"XENON_TEXTURE RAW FAIL");
#endif
    vkUnmapMemory(s.device.handle,s.buffer_memory);
    return mismatches==0;
#else
    const std::uint8_t patterns[2][4]={{0,0,255,255},{255,255,0,255}};
    unsigned mismatches=0;
    if (!bytes) return false;
#ifdef JET2_XENOS_GEOMETRY_PROBE
    const auto verdict=check_scene(bytes,frame_bytes);
    mismatches=verdict.errors;
    xsdk_log_write("XENON_GEOMETRY pixels: checked=%u errors=%u",verdict.checked,verdict.errors);
#ifdef JET2_XENOS_GEOMETRY_DIAG
    // I frame diagnostici non sostituiscono il verdetto originale.
    const char* names[]={"indexed depth OFF","indexed compare ALWAYS","nonindexed depth OFF","indexed scene depth clear 0.75","uint32 index depth OFF"};
    for(unsigned f=2;f<7;++f) {
        const auto* base=bytes+f*frame_bytes;
        unsigned green=0,nonblack=0;
        for(unsigned p=0;p<side*side;++p) {
            const auto* at=base+4*p;
            if(at[0]||at[1]||at[2])++nonblack;
            if(at[0]<3&&at[1]>252&&at[2]<3)++green;
        }
        xsdk_log_write("XENON_GEOMETRY DIAG %s: green=%u colored=%u",names[f-2],green,nonblack);
    }
    const auto alt=check_scene(bytes+5*frame_bytes,frame_bytes);
    xsdk_log_write("XENON_GEOMETRY DIAG clear 0.75: checked=%u errors=%u",alt.checked,alt.errors);
#ifdef JET2_XENOS_INDEX_DIAG
    const char* idx_names[]={"native16 first0","native32 first0","LE16 first0","LE32 first0","native16 bindOffset6 first0","native32 bindOffset12 first0"};
    for(unsigned f=7;f<13;++f) {
        unsigned green=0,colored=0;
        const auto* base=bytes+f*frame_bytes;
        for(unsigned p=0;p<side*side;++p){const auto* at=base+p*4;if(at[0]||at[1]||at[2])++colored;if(at[0]<3&&at[1]>252&&at[2]<3)++green;}
        xsdk_log_write("XENON_INDEX DIAG %s: green=%u colored=%u",idx_names[f-7],green,colored);
    }
#endif
#endif
    for(unsigned f=1;f<2;++f)for(unsigned p=0;p<side*side;++p) {
#elif defined(JET2_XENOS_TRIANGLE_PROBE)
    const auto verdict=check_triangle(bytes,frame_bytes);
    mismatches=verdict.errors;
    xsdk_log_write("XENON_SHADER pixels: inside=%u outside=%u coverage=%u errors=%u",
        verdict.interior,verdict.exterior,verdict.covered,verdict.errors);
    for (unsigned f=1;f<2;++f) for (unsigned p=0;p<side*side;++p) {
#else
    for (unsigned f=0;f<2;++f) for (unsigned p=0;p<side*side;++p) {
#endif
        const auto* found=bytes+f*frame_bytes+p*4;
        if (std::memcmp(found,patterns[f],4)!=0) {
            if (mismatches<4) xsdk_log_write("XENON_GPU mismatch frame=%u pixel=%u BGRA=%02X %02X %02X %02X",
                f,p,unsigned(found[0]),unsigned(found[1]),unsigned(found[2]),unsigned(found[3]));
            ++mismatches;
        }
    }
    // Esporta i pixel effettivamente letti dal render target (non un'immagine sintetica).
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
    FILE* ppm=std::fopen("game:\\jet2_expanded_readback.ppm","wb");
#elif defined(JET2_XENOS_INDEX_DIAG)
    FILE* ppm=std::fopen("game:\\jet2_index_diag.ppm","wb");
#elif defined(JET2_XENOS_GEOMETRY_DIAG)
    FILE* ppm=std::fopen("game:\\jet2_geometry_diag.ppm","wb");
#elif defined(JET2_XENOS_GEOMETRY_PROBE)
    FILE* ppm=std::fopen("game:\\jet2_geometry_readback.ppm","wb");
#elif defined(JET2_XENOS_TRIANGLE_PROBE)
    FILE* ppm=std::fopen("game:\\jet2_shader_readback.ppm","wb");
#else
    FILE* ppm=std::fopen("game:\\jet2_gpu_readback.ppm","wb");
#endif
    if (ppm) {
#ifdef JET2_XENOS_INDEX_DIAG
        constexpr unsigned ppm_frames=13;
#elif defined(JET2_XENOS_GEOMETRY_DIAG)
        constexpr unsigned ppm_frames=7;
#else
        constexpr unsigned ppm_frames=2;
#endif
        bool written=std::fprintf(ppm,"P6\n%u 64\n255\n",side*ppm_frames)>0;
        std::uint8_t row[side*ppm_frames*3]{};
        for (unsigned y=0;y<side;++y) {
            for (unsigned f=0;f<ppm_frames;++f) for (unsigned x=0;x<side;++x) {
                const auto* pixel=bytes+f*frame_bytes+(y*side+x)*4;
                auto* rgb=row+(f*side+x)*3;
                rgb[0]=pixel[2];rgb[1]=pixel[1];rgb[2]=pixel[0];
            }
            if (std::fwrite(row,1,sizeof(row),ppm)!=sizeof(row)) written=false;
        }
        if (std::fclose(ppm)!=0) written=false;
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
        xsdk_log_write(written?"XENON_EXPANDED IMAGE: jet2_expanded_readback.ppm":"XENON_EXPANDED IMAGE FAIL: write");
#elif defined(JET2_XENOS_INDEX_DIAG)
        xsdk_log_write(written?"XENON_INDEX DIAG IMAGE: jet2_index_diag.ppm":"XENON_INDEX DIAG IMAGE FAIL: write");
#elif defined(JET2_XENOS_GEOMETRY_DIAG)
        xsdk_log_write(written?"XENON_GEOMETRY DIAG IMAGE: jet2_geometry_diag.ppm":"XENON_GEOMETRY DIAG IMAGE FAIL: write");
#elif defined(JET2_XENOS_GEOMETRY_PROBE)
        xsdk_log_write(written?"XENON_GEOMETRY IMAGE: jet2_geometry_readback.ppm":"XENON_GEOMETRY IMAGE FAIL: write");
#elif defined(JET2_XENOS_TRIANGLE_PROBE)
        xsdk_log_write(written?"XENON_SHADER IMAGE: jet2_shader_readback.ppm":"XENON_SHADER IMAGE FAIL: write");
#else
        xsdk_log_write(written?"XENON_GPU IMAGE: jet2_gpu_readback.ppm":"XENON_GPU IMAGE FAIL: write");
#endif
    } else {
        xsdk_log_write("XENON_GPU IMAGE FAIL: open");
    }
#ifdef JET2_XENOS_GEOMETRY_DIAG
    const char* names_out[]={"original","clear","index_no_depth","index_always","draw_no_depth","clear_075","index32_no_depth"
#ifdef JET2_XENOS_INDEX_DIAG
        ,"native16_first0","native32_first0","LE16_first0","LE32_first0","native16_bind6_first0","native32_bind12_first0"
#endif
    };
    for(unsigned f=0;f<sizeof(names_out)/sizeof(names_out[0]);++f) {
        char file[96]{};
        std::snprintf(file,sizeof(file),"game:\\jet2_geom_%s.ppm",names_out[f]);
        FILE* p=std::fopen(file,"wb");if(!p)continue;
        std::fprintf(p,"P6\n64 64\n255\n");
        for(unsigned y=0;y<side;++y) {
            std::uint8_t row[side*3]{};
            for(unsigned x=0;x<side;++x) {
                const auto* at=bytes+f*frame_bytes+(y*side+x)*4;
                row[x*3]=at[2];row[x*3+1]=at[1];row[x*3+2]=at[0];
            }
            std::fwrite(row,1,sizeof(row),p);
        }
        std::fclose(p);
    }
#endif
    vkUnmapMemory(s.device.handle,s.buffer_memory);
    if (mismatches) xsdk_log_write("XENON_GPU FAIL: %u pixel errati",mismatches);
    return mismatches==0;
#endif
}
} // namespace

#ifdef JET2_XENOS_GEOMETRY_PROBE
int run_xenos_geometry_probe() {
#elif defined(JET2_XENOS_TEXTURE_PROBE)
int run_xenos_texture_probe() {
#elif defined(JET2_XENOS_TRIANGLE_PROBE)
int run_xenos_triangle_probe() {
#else
int run_xenos_offscreen_probe() {
#endif
    Resources r;
    if (!ok("instance",create_instance(vkGetInstanceProcAddr,false,r.instance))) return 1;
    VkPhysicalDevice physical=VK_NULL_HANDLE;
    if (!ok("physical",physical_device(vkGetInstanceProcAddr,r.instance,physical))) return 1;
    if (!ok("device+queue",create_device(vkGetInstanceProcAddr,r.instance,physical,VK_NULL_HANDLE,{},r.device))) return 1;
    xsdk_log_write("XENON_GPU PASS: Vulkan device + graphics queue (offscreen)");
    if (!make_resources(r,physical) || !render(r) || !verify(r)) return 1;
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
    xsdk_log_write("XENON_EXPANDED PASS: indexed source expanded to nonindexed draw streams, depth rejection and alpha blend");
#elif defined(JET2_XENOS_GEOMETRY_PROBE)
    xsdk_log_write("XENON_GEOMETRY PASS: uint16/uint32 indices, firstIndex, baseVertex, depth rejection and alpha blend");
#elif defined(JET2_XENOS_TEXTURE_PROBE)
    xsdk_log_write("XENON_TEXTURE PASS: sampled BGRA8 BC1 BC2 BC3, color and alpha readback");
#ifdef JET2_XENOS_HLSL_PROBE
    xsdk_log_write("XENON_HLSL PASS: DXC SPIR-V 1.0, runtime Xenos compile, combined binding 2 and UBO b1");
#endif
#elif defined(JET2_XENOS_TRIANGLE_PROBE)
    xsdk_log_write("XENON_SHADER PASS: RGB triangle, guarded coverage, interpolation and cyan control");
#else
    xsdk_log_write("XENON_GPU PASS: 8192 BGRA pixels, two render-pass clear resolves and readback");
#endif
    return 0;
}
#ifndef JET2_INTEGRATED_GPU_PROBE
#ifdef JET2_XENOS_GEOMETRY_PROBE
int main() { return run_xenos_geometry_probe(); }
#elif defined(JET2_XENOS_TEXTURE_PROBE)
int main() { return run_xenos_texture_probe(); }
#elif defined(JET2_XENOS_TRIANGLE_PROBE)
int main() { return run_xenos_triangle_probe(); }
#else
int main() { return run_xenos_offscreen_probe(); }
#endif
#endif
