// Pipeline minima comune per il primo test geometrico Xenos.
#pragma once
#include "xenos_device.hpp"
#include <cstring>
extern "C" {
extern const std::uint32_t triangle_vert_spirv[210];
extern const std::uint32_t triangle_frag_spirv[93];
}

namespace jet2::xbox360::graphics {
struct TrianglePipeline {
    VkBuffer vertices=VK_NULL_HANDLE;
    VkDeviceMemory memory=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE;
    VkPipeline pipeline=VK_NULL_HANDLE;
    void destroy(VkDevice d) {
        if (pipeline) vkDestroyPipeline(d,pipeline,nullptr);
        if (layout) vkDestroyPipelineLayout(d,layout,nullptr);
        if (vertices) vkDestroyBuffer(d,vertices,nullptr);
        if (memory) vkFreeMemory(d,memory,nullptr);
        *this={};
    }
};
inline VkResult create_triangle(VkDevice d,VkPhysicalDevice physical,VkRenderPass pass,
                                VkExtent2D extent,TrianglePipeline& out) {
    // Attributi e float sono in ordine nativo della CPU; il layer configura fetch Xenos.
    constexpr float vertices[][8] = {
        {0,-0.75f,0,1,1,0,0,1}, {-0.75f,0.75f,0,1,0,1,0,1}, {0.75f,0.75f,0,1,0,0,1,1}
    };
    VkBufferCreateInfo bc{};
    bc.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bc.size=sizeof(vertices); bc.usage=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    VkResult r=vkCreateBuffer(d,&bc,nullptr,&out.vertices); if(r!=VK_SUCCESS) return r;
    VkMemoryRequirements req{}; vkGetBufferMemoryRequirements(d,out.vertices,&req);
    VkPhysicalDeviceMemoryProperties memories{}; vkGetPhysicalDeviceMemoryProperties(physical,&memories);
    const auto type=memory_type(memories,req.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if(type==UINT32_MAX) return VK_ERROR_FEATURE_NOT_PRESENT;
    VkMemoryAllocateInfo ai{}; ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize=req.size; ai.memoryTypeIndex=type;
    r=vkAllocateMemory(d,&ai,nullptr,&out.memory); if(r!=VK_SUCCESS) return r;
    r=vkBindBufferMemory(d,out.vertices,out.memory,0); if(r!=VK_SUCCESS) return r;
    void* mapped=nullptr; r=vkMapMemory(d,out.memory,0,sizeof(vertices),0,&mapped);
    if(r!=VK_SUCCESS) return r;
    if(!mapped) return VK_ERROR_MEMORY_MAP_FAILED;
    std::memcpy(mapped,vertices,sizeof(vertices)); vkUnmapMemory(d,out.memory);
    VkPipelineLayoutCreateInfo li{}; li.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    r=vkCreatePipelineLayout(d,&li,nullptr,&out.layout); if(r!=VK_SUCCESS) return r;
    VkShaderModule modules[2]{};
    const std::uint32_t* words[]={triangle_vert_spirv,triangle_frag_spirv};
    const std::size_t sizes[]={sizeof(triangle_vert_spirv),sizeof(triangle_frag_spirv)};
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
    const VkVertexInputBindingDescription binding{0,32,VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription attributes[]={{0,0,VK_FORMAT_R32G32B32A32_SFLOAT,0},{1,0,VK_FORMAT_R32G32B32A32_SFLOAT,16}};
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
inline void draw_triangle(VkCommandBuffer cmd,const TrianglePipeline& t) {
    const VkDeviceSize offset=0;
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,t.pipeline);
    vkCmdBindVertexBuffers(cmd,0,1,&t.vertices,&offset);
    vkCmdDraw(cmd,3,1,0,0);
}
} // namespace
