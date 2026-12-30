// Gate geometria: stato gpu::State, indici nativi, D24S8 e blend.
#pragma once
#include "xenos_triangle.hpp" // due shader sintetici pinned già validati
#include "xenos_buffer.hpp"
#include "xenos_render_state.hpp"
#include "geometry_pixels.hpp"
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
#include "xenos_expand_indices.hpp"
#endif
namespace jet2::xbox360::graphics {
struct IndexedScene {
    VkBuffer vertices=VK_NULL_HANDLE,indices=VK_NULL_HANDLE,wide_indices=VK_NULL_HANDLE;
    VkDeviceMemory vertex_memory=VK_NULL_HANDLE,index_memory=VK_NULL_HANDLE,wide_index_memory=VK_NULL_HANDLE;
    VkImage depth=VK_NULL_HANDLE;
    VkDeviceMemory depth_memory=VK_NULL_HANDLE;
    VkImageView depth_view=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE;
    VkPipeline opaque=VK_NULL_HANDLE,transparent=VK_NULL_HANDLE;
    VkPipeline diagnostic_off=VK_NULL_HANDLE,diagnostic_always=VK_NULL_HANDLE;
#ifdef JET2_XENOS_INDEX_DIAG
    VkBuffer direct_indices[4]{};
    VkDeviceMemory direct_memory[4]{};
#endif
    void destroy(VkDevice d) {
        if(opaque)vkDestroyPipeline(d,opaque,nullptr);
        if(transparent)vkDestroyPipeline(d,transparent,nullptr);
        if(diagnostic_off)vkDestroyPipeline(d,diagnostic_off,nullptr);
        if(diagnostic_always)vkDestroyPipeline(d,diagnostic_always,nullptr);
        if(layout)vkDestroyPipelineLayout(d,layout,nullptr);
        if(vertices)vkDestroyBuffer(d,vertices,nullptr);
        if(vertex_memory)vkFreeMemory(d,vertex_memory,nullptr);
        if(indices)vkDestroyBuffer(d,indices,nullptr);
        if(index_memory)vkFreeMemory(d,index_memory,nullptr);
        if(wide_indices)vkDestroyBuffer(d,wide_indices,nullptr);
        if(wide_index_memory)vkFreeMemory(d,wide_index_memory,nullptr);

#ifdef JET2_XENOS_INDEX_DIAG
        for(unsigned i=0;i<4;++i){if(direct_indices[i])vkDestroyBuffer(d,direct_indices[i],nullptr);if(direct_memory[i])vkFreeMemory(d,direct_memory[i],nullptr);}
#endif
        if(depth_view)vkDestroyImageView(d,depth_view,nullptr);
        if(depth)vkDestroyImage(d,depth,nullptr);
        if(depth_memory)vkFreeMemory(d,depth_memory,nullptr);
        *this={};
    }
};
inline VkResult create_depth(VkDevice d,VkPhysicalDevice physical,VkExtent2D extent,IndexedScene& out) {
    VkPhysicalDeviceMemoryProperties memories{};vkGetPhysicalDeviceMemoryProperties(physical,&memories);
    VkFormatProperties format{};vkGetPhysicalDeviceFormatProperties(physical,VK_FORMAT_D24_UNORM_S8_UINT,&format);
    if(!(format.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))return VK_ERROR_FORMAT_NOT_SUPPORTED;
    VkImageCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;ci.imageType=VK_IMAGE_TYPE_2D;
    ci.format=VK_FORMAT_D24_UNORM_S8_UINT;ci.extent={extent.width,extent.height,1};ci.mipLevels=1;ci.arrayLayers=1;
    ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    auto r=vkCreateImage(d,&ci,nullptr,&out.depth);if(r!=VK_SUCCESS)return r;
    VkMemoryRequirements req{};vkGetImageMemoryRequirements(d,out.depth,&req);
    auto type=memory_type(memories,req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if(type==UINT32_MAX)return VK_ERROR_FEATURE_NOT_PRESENT;
    VkMemoryAllocateInfo ai{};ai.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;ai.allocationSize=req.size;ai.memoryTypeIndex=type;
    r=vkAllocateMemory(d,&ai,nullptr,&out.depth_memory);if(r!=VK_SUCCESS)return r;
    r=vkBindImageMemory(d,out.depth,out.depth_memory,0);if(r!=VK_SUCCESS)return r;
    VkImageViewCreateInfo vi{};vi.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image=out.depth;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=ci.format;
    vi.subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,0,1,0,1};
    return vkCreateImageView(d,&vi,nullptr,&out.depth_view);
}
inline VkResult create_scene_pipeline(VkDevice d,VkRenderPass pass,VkExtent2D extent,VkPipelineLayout layout,
        bool transparent,VkPipeline& pipeline,unsigned diagnostic=0) {
    SceneState fixture{};
    if(transparent){
        fixture.blendEnable=1;fixture.srcColour=4;fixture.dstColour=5; // source alpha + inverse source alpha
        fixture.srcAlpha=1;fixture.dstAlpha=5;fixture.depthWrite=0;
    }
    if(diagnostic==1){fixture.depthEnable=0;fixture.depthWrite=0;}
    if(diagnostic==2){fixture.depthFunc=7;fixture.depthWrite=1;}
    RenderState state{};
    if(!convert_state(fixture,true,false,0,state))return VK_ERROR_FEATURE_NOT_PRESENT;
    VkResult r=VK_SUCCESS;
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
    VertexLayout vl{};
    if(!vertex_layout(0x0003,32,16,vl)){
        for(auto m:modules)vkDestroyShaderModule(d,m,nullptr);
        return VK_ERROR_FEATURE_NOT_PRESENT;
    }
    VkPipelineVertexInputStateCreateInfo vi{}; vi.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount=1; vi.pVertexBindingDescriptions=&vl.binding;
    vi.vertexAttributeDescriptionCount=vl.count; vi.pVertexAttributeDescriptions=vl.attributes;

    const VkViewport viewport{0,0,float(extent.width),float(extent.height),0,1};
    const VkRect2D scissor{{0,0},extent};
    VkPipelineViewportStateCreateInfo vp{}; vp.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount=1;vp.pViewports=&viewport;vp.scissorCount=1;vp.pScissors=&scissor;

    VkPipelineMultisampleStateCreateInfo ms{}; ms.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendStateCreateInfo blend{};blend.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount=1;blend.pAttachments=&state.blend;
    VkGraphicsPipelineCreateInfo pi{};pi.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pi.stageCount=2;pi.pStages=stages;pi.pVertexInputState=&vi;pi.pInputAssemblyState=&state.assembly;
    pi.pViewportState=&vp;pi.pRasterizationState=&state.raster;pi.pMultisampleState=&ms;pi.pColorBlendState=&blend;pi.pDepthStencilState=&state.depth;
    pi.layout=layout;pi.renderPass=pass;
    r=vkCreateGraphicsPipelines(d,VK_NULL_HANDLE,1,&pi,nullptr,&pipeline);
    for(auto m:modules) vkDestroyShaderModule(d,m,nullptr);
    return r;
}
inline VkResult create_scene(VkDevice d,VkPhysicalDevice physical,VkRenderPass pass,VkExtent2D extent,IndexedScene& out) {
    VkPhysicalDeviceMemoryProperties memories{};vkGetPhysicalDeviceMemoryProperties(physical,&memories);
    constexpr auto vertices=make_scene_vertices();
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
    std::array<float,scene_draws*6*8> expanded{};
    for(unsigned i=0;i<scene_draws;++i) {
        ExpansionPlan plan{};
        if(!expand_indexed_vertices(vertices.data(),vertices.size()*sizeof(float),scene_draws*4,32,
                scene_indices,sizeof(scene_indices)/sizeof(scene_indices[0]),3,6,static_cast<std::int32_t>(4*i),false,
                expanded.data()+i*6*8,6*8*sizeof(float),plan)||plan.bytes!=6*32)
            return VK_ERROR_INITIALIZATION_FAILED;
    }
    auto r=upload_buffer(d,memories,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,expanded.data(),expanded.size()*sizeof(float),out.vertices,out.vertex_memory);
    if(r!=VK_SUCCESS)return r;
#else
    std::uint16_t indices[sizeof(scene_indices)/sizeof(scene_indices[0])]{};
    if(!narrow_indices(scene_indices,sizeof(indices)/sizeof(indices[0]),4,indices,sizeof(indices)/sizeof(indices[0])))
        return VK_ERROR_INITIALIZATION_FAILED;
    auto r=upload_buffer(d,memories,VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,vertices.data(),vertices.size()*sizeof(float),out.vertices,out.vertex_memory);
    if(r!=VK_SUCCESS)return r;
    r=upload_buffer(d,memories,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,indices,sizeof(indices),out.indices,out.index_memory);
    if(r!=VK_SUCCESS)return r;
    r=upload_buffer(d,memories,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,scene_indices,sizeof(scene_indices),out.wide_indices,out.wide_index_memory);
    if(r!=VK_SUCCESS)return r;
#endif // indexed/expanded
#ifdef JET2_XENOS_INDEX_DIAG
    constexpr std::uint16_t native16[]={1,3,2,3,0,2};
    constexpr std::uint32_t native32[]={1,3,2,3,0,2};
    // Diagnostica soltanto: LE deliberatamente, non cambiare il
    // contratto Vulkan nativo dei buffer nel renderer definitivo.
    constexpr std::uint8_t le16[]={1,0,3,0,2,0,3,0,0,0,2,0};
    constexpr std::uint8_t le32[]={1,0,0,0,3,0,0,0,2,0,0,0,3,0,0,0,0,0,0,0,2,0,0,0};
    const void* data[]={native16,native32,le16,le32};
    constexpr std::size_t sizes[]={sizeof(native16),sizeof(native32),sizeof(le16),sizeof(le32)};
    for(unsigned i=0;i<4;++i) {
        r=upload_buffer(d,memories,VK_BUFFER_USAGE_INDEX_BUFFER_BIT,data[i],sizes[i],out.direct_indices[i],out.direct_memory[i]);
        if(r!=VK_SUCCESS)return r;
        void* mapped=nullptr;r=vkMapMemory(d,out.direct_memory[i],0,sizes[i],0,&mapped);
        if(r!=VK_SUCCESS||!mapped)return VK_ERROR_MEMORY_MAP_FAILED;
        if(std::memcmp(mapped,data[i],sizes[i])!=0){
            vkUnmapMemory(d,out.direct_memory[i]);return VK_ERROR_INITIALIZATION_FAILED;
        }
        vkUnmapMemory(d,out.direct_memory[i]);
    }
#endif
    VkPipelineLayoutCreateInfo li{};li.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    r=vkCreatePipelineLayout(d,&li,nullptr,&out.layout);if(r!=VK_SUCCESS)return r;
    r=create_scene_pipeline(d,pass,extent,out.layout,false,out.opaque);if(r!=VK_SUCCESS)return r;
    r=create_scene_pipeline(d,pass,extent,out.layout,true,out.transparent);if(r!=VK_SUCCESS)return r;
#ifdef JET2_XENOS_GEOMETRY_DIAG
    r=create_scene_pipeline(d,pass,extent,out.layout,false,out.diagnostic_off,1);if(r!=VK_SUCCESS)return r;
    return create_scene_pipeline(d,pass,extent,out.layout,false,out.diagnostic_always,2);
#else
    return r;
#endif
}
inline void diagnostic_geometry(VkCommandBuffer cmd,const IndexedScene& s,unsigned mode) {
    const VkDeviceSize offset=0;
    vkCmdBindVertexBuffers(cmd,0,1,&s.vertices,&offset);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,mode==1?s.diagnostic_always:s.diagnostic_off);
    if(mode==2) { // BR, TL, BL: mezza quad verde senza indice.
        vkCmdDraw(cmd,3,1,0,0);
    } else {
        vkCmdBindIndexBuffer(cmd,mode==3?s.wide_indices:s.indices,0,mode==3?VK_INDEX_TYPE_UINT32:VK_INDEX_TYPE_UINT16);
        vkCmdDrawIndexed(cmd,6,1,3,0,0);
    }
}
#ifdef JET2_XENOS_INDEX_DIAG
inline void diagnostic_index_format(VkCommandBuffer cmd,const IndexedScene& s,unsigned mode) {
    const VkDeviceSize offset=0;
    vkCmdBindVertexBuffers(cmd,0,1,&s.vertices,&offset);
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,s.diagnostic_off);
    if(mode<4) {
        vkCmdBindIndexBuffer(cmd,s.direct_indices[mode],0,mode%2?VK_INDEX_TYPE_UINT32:VK_INDEX_TYPE_UINT16);
    } else {
        // Stesso indirizzo effettivo del vecchio firstIndex=3,
        // ma offset del binding diverso, firstIndex realmente zero.
        vkCmdBindIndexBuffer(cmd,mode==4?s.indices:s.wide_indices,mode==4?6:12,
            mode==4?VK_INDEX_TYPE_UINT16:VK_INDEX_TYPE_UINT32);
    }
    vkCmdDrawIndexed(cmd,6,1,0,0,0);
}
#endif
inline void draw_indexed_scene(VkCommandBuffer cmd,const IndexedScene& s) {
    const VkDeviceSize offset=0;
    vkCmdBindVertexBuffers(cmd,0,1,&s.vertices,&offset);
#ifndef JET2_XENOS_GEOMETRY_EXPANDED
    vkCmdBindIndexBuffer(cmd,s.indices,0,VK_INDEX_TYPE_UINT16);
#endif
    for(unsigned i=0;i<scene_draws;++i) {
#ifndef JET2_XENOS_GEOMETRY_EXPANDED
        if(i==scene_draws-1)vkCmdBindIndexBuffer(cmd,s.wide_indices,0,VK_INDEX_TYPE_UINT32);
#endif
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,scene_quads[i].transparent?s.transparent:s.opaque);
#ifdef JET2_XENOS_GEOMETRY_EXPANDED
        vkCmdDraw(cmd,6,1,i*6,0);
#else
        vkCmdDrawIndexed(cmd,6,1,3,static_cast<std::int32_t>(4*i),0);
#endif
    }
}
}
