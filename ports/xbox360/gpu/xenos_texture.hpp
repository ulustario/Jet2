// Pipeline di campionamento per Vulkan4Xenon. Stage buffer, texture native,
// layout e descriptor set separati, riusati nei quattro draw.
#pragma once
#include "xenos_device.hpp"
#include "xenos_buffer.hpp"
#include "texture_pixels.hpp"
#include <cstring>
#ifdef JET2_XENOS_HLSL_PROBE
#include <vulkan4xenon.h>
#endif
extern "C" {
#ifdef JET2_XENOS_HLSL_PROBE
extern const std::uint32_t hlsl_texture_vert[],hlsl_texture_frag[];
extern const std::size_t hlsl_texture_vert_bytes,hlsl_texture_frag_bytes;
#else
extern const std::uint32_t texture_vert_spirv[222];
extern const std::uint32_t texture_frag_spirv[139];
#endif
}

namespace jet2::xbox360::graphics {
constexpr VkFormat native_texture_formats[]={VK_FORMAT_B8G8R8A8_UNORM,VK_FORMAT_BC1_RGBA_UNORM_BLOCK,VK_FORMAT_BC2_UNORM_BLOCK,VK_FORMAT_BC3_UNORM_BLOCK};
struct TexturePipeline {
    VkBuffer vertices=VK_NULL_HANDLE,staging=VK_NULL_HANDLE;
    VkDeviceMemory vertex_memory=VK_NULL_HANDLE,staging_memory=VK_NULL_HANDLE;
#ifdef JET2_XENOS_HLSL_PROBE
    VkBuffer constants=VK_NULL_HANDLE;
    VkDeviceMemory constants_memory=VK_NULL_HANDLE;
#endif
    VkImage images[texture_count]{};
    VkDeviceMemory memory[texture_count]{};
    VkImageView views[texture_count]{};
    VkDescriptorSet sets[texture_count]{};
    VkSampler sampler=VK_NULL_HANDLE;
    VkDescriptorSetLayout set_layout=VK_NULL_HANDLE;
    VkDescriptorPool pool=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE;
    VkPipeline pipeline=VK_NULL_HANDLE;
    void destroy(VkDevice d) {
        if(pipeline) vkDestroyPipeline(d,pipeline,nullptr);
        if(layout) vkDestroyPipelineLayout(d,layout,nullptr);
        if(pool) vkDestroyDescriptorPool(d,pool,nullptr);
        if(set_layout) vkDestroyDescriptorSetLayout(d,set_layout,nullptr);
        if(sampler) vkDestroySampler(d,sampler,nullptr);
        for(unsigned i=0;i<texture_count;++i) {
            if(views[i]) vkDestroyImageView(d,views[i],nullptr);
            if(images[i]) vkDestroyImage(d,images[i],nullptr);
            if(memory[i]) vkFreeMemory(d,memory[i],nullptr);
        }
        if(vertices) vkDestroyBuffer(d,vertices,nullptr);
        if(vertex_memory) vkFreeMemory(d,vertex_memory,nullptr);
        if(staging) vkDestroyBuffer(d,staging,nullptr);
        if(staging_memory) vkFreeMemory(d,staging_memory,nullptr);
#ifdef JET2_XENOS_HLSL_PROBE
        if(constants)vkDestroyBuffer(d,constants,nullptr);
        if(constants_memory)vkFreeMemory(d,constants_memory,nullptr);
#endif
        *this={};
    }
};
inline VkResult check_texture_format(VkPhysicalDevice physical,VkFormat format) {
    // BC globale false: il supporto nativo va verificato per ogni formato e uso.
    VkFormatProperties p{};vkGetPhysicalDeviceFormatProperties(physical,format,&p);
    if(!(p.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))return VK_ERROR_FORMAT_NOT_SUPPORTED;
    VkImageFormatProperties image{};
    const auto r=vkGetPhysicalDeviceImageFormatProperties(physical,format,VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,0,&image);
    if(r!=VK_SUCCESS)return r;
    if(image.maxExtent.width<tex_side||image.maxExtent.height<tex_side||image.maxMipLevels<1||image.maxArrayLayers<1||
       !(image.sampleCounts&VK_SAMPLE_COUNT_1_BIT))return VK_ERROR_FORMAT_NOT_SUPPORTED;
    return VK_SUCCESS;
}
inline VkResult create_textures(VkDevice d,VkPhysicalDevice physical,VkRenderPass pass,VkExtent2D extent,TexturePipeline& out) {
#ifdef JET2_XENOS_HLSL_PROBE
    constexpr float vertices[][8] = {
        {-0.75f,-0.75f,0,1,0,0,0,0},{0.75f,-0.75f,0,1,1,0,0,0},{-0.75f,0.75f,0,1,0,1,0,0},
        {0.75f,-0.75f,0,1,1,0,0,0},{0.75f,0.75f,0,1,1,1,0,0},{-0.75f,0.75f,0,1,0,1,0,0}
    };
#else
    constexpr float vertices[][6] = {
        {-0.75f,-0.75f,0,1,0,0},{0.75f,-0.75f,0,1,1,0},{-0.75f,0.75f,0,1,0,1},
        {0.75f,-0.75f,0,1,1,0},{0.75f,0.75f,0,1,1,1},{-0.75f,0.75f,0,1,0,1}
    };
    #endif
    VkPhysicalDeviceMemoryProperties memories{};vkGetPhysicalDeviceMemoryProperties(physical,&memories);
    const auto fixture=texture_fixture();
    auto r=upload_buffer(d,memories,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,vertices,sizeof(vertices),out.vertices,out.vertex_memory);
    if(r!=VK_SUCCESS)return r;
    r=upload_buffer(d,memories,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,fixture.data(),fixture.size(),out.staging,out.staging_memory);
    if(r!=VK_SUCCESS)return r;
#ifdef JET2_XENOS_HLSL_PROBE
    constexpr float colour_scale[4]={0.5f,1,0.25f,1};
    r=upload_buffer(d,memories,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,colour_scale,sizeof(colour_scale),out.constants,out.constants_memory);
    if(r!=VK_SUCCESS)return r;
#endif
    for(unsigned i=0;i<texture_count;++i) {
        r=check_texture_format(physical,native_texture_formats[i]);if(r!=VK_SUCCESS)return r;
        VkImageCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;ci.imageType=VK_IMAGE_TYPE_2D;
        ci.format=native_texture_formats[i];ci.extent={tex_side,tex_side,1};ci.mipLevels=1;ci.arrayLayers=1;
        ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;
        ci.usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        r=vkCreateImage(d,&ci,nullptr,&out.images[i]);if(r!=VK_SUCCESS)return r;
        VkMemoryRequirements req{};vkGetImageMemoryRequirements(d,out.images[i],&req);
        const auto type=memory_type(memories,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if(type==UINT32_MAX)return VK_ERROR_FEATURE_NOT_PRESENT;
        VkMemoryAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;ai.allocationSize=req.size;ai.memoryTypeIndex=type;
        r=vkAllocateMemory(d,&ai,nullptr,&out.memory[i]);if(r!=VK_SUCCESS)return r;
        r=vkBindImageMemory(d,out.images[i],out.memory[i],0);if(r!=VK_SUCCESS)return r;
        VkImageViewCreateInfo vi{};vi.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vi.image=out.images[i];vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=ci.format;
        vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        r=vkCreateImageView(d,&vi,nullptr,&out.views[i]);if(r!=VK_SUCCESS)return r;
    }
    VkSamplerCreateInfo si{};si.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    si.magFilter=VK_FILTER_NEAREST;si.minFilter=VK_FILTER_NEAREST;si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;si.addressModeV=si.addressModeU;si.addressModeW=si.addressModeU;
    r=vkCreateSampler(d,&si,nullptr,&out.sampler);if(r!=VK_SUCCESS)return r;
#ifdef JET2_XENOS_HLSL_PROBE
    constexpr unsigned texture_binding=2;
    const VkDescriptorSetLayoutBinding binding_info[]={
        {1,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {texture_binding,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}
    };
#else
    constexpr unsigned texture_binding=0;
    const VkDescriptorSetLayoutBinding binding_info[]={{texture_binding,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
#endif
    VkDescriptorSetLayoutCreateInfo di{};di.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    di.bindingCount=sizeof(binding_info)/sizeof(binding_info[0]);di.pBindings=binding_info;
    r=vkCreateDescriptorSetLayout(d,&di,nullptr,&out.set_layout);if(r!=VK_SUCCESS)return r;
#ifdef JET2_XENOS_HLSL_PROBE
    const VkDescriptorPoolSize ps[]={{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,texture_count},{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,texture_count}};
#else
    const VkDescriptorPoolSize ps[]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,texture_count}};
#endif
    VkDescriptorPoolCreateInfo pc{};pc.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pc.maxSets=texture_count;pc.poolSizeCount=sizeof(ps)/sizeof(ps[0]);pc.pPoolSizes=ps;
    r=vkCreateDescriptorPool(d,&pc,nullptr,&out.pool);if(r!=VK_SUCCESS)return r;
    VkDescriptorSetLayout layouts[texture_count];for(auto& l:layouts)l=out.set_layout;
    VkDescriptorSetAllocateInfo da{};da.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    da.descriptorPool=out.pool;da.descriptorSetCount=texture_count;da.pSetLayouts=layouts;
    r=vkAllocateDescriptorSets(d,&da,out.sets);if(r!=VK_SUCCESS)return r;
    for(unsigned i=0;i<texture_count;++i) {
        const VkDescriptorImageInfo image{out.sampler,out.views[i],VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet write{};write.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet=out.sets[i];write.dstBinding=texture_binding;write.descriptorCount=1;
        write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;
        vkUpdateDescriptorSets(d,1,&write,0,nullptr);
#ifdef JET2_XENOS_HLSL_PROBE
        const VkDescriptorBufferInfo ubo{out.constants,0,16};
        VkWriteDescriptorSet constant{};constant.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        constant.dstSet=out.sets[i];constant.dstBinding=1;constant.descriptorCount=1;
        constant.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;constant.pBufferInfo=&ubo;
        vkUpdateDescriptorSets(d,1,&constant,0,nullptr);
#endif
    }
    VkPipelineLayoutCreateInfo li{};li.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    li.setLayoutCount=1;li.pSetLayouts=&out.set_layout;
    r=vkCreatePipelineLayout(d,&li,nullptr,&out.layout);if(r!=VK_SUCCESS)return r;
    VkShaderModule modules[2]{};
#ifdef JET2_XENOS_HLSL_PROBE
    const std::uint32_t* words[]={hlsl_texture_vert,hlsl_texture_frag};
    const std::size_t sizes[]={hlsl_texture_vert_bytes,hlsl_texture_frag_bytes};
#else
    const std::uint32_t* words[]={texture_vert_spirv,texture_frag_spirv};
    const std::size_t sizes[]={sizeof(texture_vert_spirv),sizeof(texture_frag_spirv)};
#endif
    for(unsigned i=0;i<2;++i) {
        VkShaderModuleCreateInfo si{}; si.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        si.codeSize=sizes[i]; si.pCode=words[i];
        r=vkCreateShaderModule(d,&si,nullptr,&modules[i]);
        if(r!=VK_SUCCESS) {
            for(auto m:modules) if(m) vkDestroyShaderModule(d,m,nullptr);
            return r;
        }
    }
    VkPipelineShaderStageCreateInfo stages[2]{};
    for(unsigned i=0;i<2;++i) {
        stages[i].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage=i?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].module=modules[i]; stages[i].pName="main";
    }
#ifdef JET2_XENOS_HLSL_PROBE
    const VkVertexInputBindingDescription binding{0,32,VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[]={{0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,VK_FORMAT_R32G32B32A32_SFLOAT,16}};
#else
    const VkVertexInputBindingDescription binding{0,24,VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[]={{0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,VK_FORMAT_R32G32_SFLOAT,16}};
#endif
    VkPipelineVertexInputStateCreateInfo vi{}; vi.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount=1; vi.pVertexBindingDescriptions=&binding;
    vi.vertexAttributeDescriptionCount=2; vi.pVertexAttributeDescriptions=attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{}; assembly.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    const VkViewport viewport{0,0,float(extent.width),float(extent.height),0,1};
    const VkRect2D scissor{{0,0},extent};
    VkPipelineViewportStateCreateInfo vp{}; vp.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount=1;vp.pViewports=&viewport;vp.scissorCount=1;vp.pScissors=&scissor;
    VkPipelineRasterizationStateCreateInfo raster{}; raster.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;
    raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
    VkPipelineMultisampleStateCreateInfo ms{}; ms.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState attachment{};
    attachment.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blend{};blend.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount=1;blend.pAttachments=&attachment;
    VkGraphicsPipelineCreateInfo pi{};pi.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pi.stageCount=2;pi.pStages=stages;pi.pVertexInputState=&vi;pi.pInputAssemblyState=&assembly;
    pi.pViewportState=&vp;pi.pRasterizationState=&raster;pi.pMultisampleState=&ms;pi.pColorBlendState=&blend;
    pi.layout=out.layout;pi.renderPass=pass;
    r=vkCreateGraphicsPipelines(d,VK_NULL_HANDLE,1,&pi,nullptr,&out.pipeline);
    for(auto m:modules) vkDestroyShaderModule(d,m,nullptr);
    return r;
}
inline void texture_transition(VkCommandBuffer cmd,VkImage image,bool uploaded) {
    VkImageMemoryBarrier b{};b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.srcAccessMask=uploaded?VK_ACCESS_TRANSFER_WRITE_BIT:0;
    b.dstAccessMask=uploaded?VK_ACCESS_SHADER_READ_BIT:VK_ACCESS_TRANSFER_WRITE_BIT;
    b.oldLayout=uploaded?VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:VK_IMAGE_LAYOUT_UNDEFINED;
    b.newLayout=uploaded?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
    b.image=image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    vkCmdPipelineBarrier(cmd,uploaded?VK_PIPELINE_STAGE_TRANSFER_BIT:VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        uploaded?VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT:VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&b);
}
inline void record_texture_upload(VkCommandBuffer cmd,const TexturePipeline& t) {
    for(unsigned i=0;i<texture_count;++i) {
        texture_transition(cmd,t.images[i],false);
        VkBufferImageCopy copy{};copy.bufferOffset=i*staging_stride;copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.imageExtent={tex_side,tex_side,1};
        vkCmdCopyBufferToImage(cmd,t.staging,t.images[i],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        texture_transition(cmd,t.images[i],true);
    }
}
inline void draw_texture(VkCommandBuffer cmd,const TexturePipeline& t,unsigned format) {
    const VkDeviceSize offset=0;
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,t.pipeline);
    vkCmdBindVertexBuffers(cmd,0,1,&t.vertices,&offset);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,t.layout,0,1,&t.sets[format],0,nullptr);
    vkCmdDraw(cmd,6,1,0,0);
}
} // namespace
