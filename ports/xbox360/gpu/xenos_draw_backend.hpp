// Adapter di gpu::Draw (host/gpu.h) al command buffer Vulkan4Xenon.
#pragma once
#include "xenos_render_state.hpp"
#include "xenos_shader_cache.hpp"
#include <cmath>
#include <limits>
namespace jet2::xbox360::graphics {
struct DrawPipeline {
    VkPipeline handle=VK_NULL_HANDLE;
    VkPipelineLayout layout=VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptors=VK_NULL_HANDLE;
    MaterialPlan material{};
    void destroy(VkDevice d) {
        if(handle)vkDestroyPipeline(d,handle,nullptr);
        if(layout)vkDestroyPipelineLayout(d,layout,nullptr);
        if(descriptors)vkDestroyDescriptorSetLayout(d,descriptors,nullptr);
        *this={};
    }
};
template<class Sampler>
inline bool sampler_info(const Sampler& s,bool af_enabled,VkSamplerCreateInfo& out) {
    constexpr VkSamplerAddressMode addresses[]{VK_SAMPLER_ADDRESS_MODE_REPEAT,VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT,
        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER};
    out={};out.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    bool border=false;
    for(unsigned i=0;i<3;++i) {
        if(s.address[i]>=4)return false;
        border|=s.address[i]==3;
    }
    out.addressModeU=addresses[s.address[0]];out.addressModeV=addresses[s.address[1]];out.addressModeW=addresses[s.address[2]];
    if(border) {
        bool white=true,black=true;
        for(float f:s.border){white&=f==1;black&=f==0;}
        if(!white&&!black)return false;
        out.borderColor=white?VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE:VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    }
    if(!std::isfinite(s.lodBias)||std::abs(s.lodBias)>15||!std::isfinite(s.maxLod)||s.maxLod<0)return false;
    out.mipLodBias=s.lodBias;out.maxLod=s.maxLod;
    out.minFilter=(s.minLinear||s.anisotropic)?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
    out.magFilter=(s.magLinear||s.anisotropic)?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
    out.mipmapMode=(s.mipLinear||s.anisotropic)?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
    if(s.anisotropic&&(!af_enabled||s.maxAnisotropy<1||s.maxAnisotropy>16))return false;
    out.anisotropyEnable=s.anisotropic;out.maxAnisotropy=s.anisotropic?s.maxAnisotropy:1;
    return true;
}
template<class State>
inline VkResult create_draw_pipeline(VkDevice d,VkRenderPass pass,VkSampleCountFlagBits samples,
    const State& state,bool has_depth,bool wireframe,std::uint8_t stencil,const CachedShader& vs,
    const CachedShader& ps,std::uint16_t attributes,unsigned stride,unsigned attribute_limit,DrawPipeline& result) {
    RenderState rs{};VertexLayout vertices{};
    if(result.handle||result.layout||result.descriptors||!pass||!vs.module||!ps.module||!vs.entry||!ps.entry||
        !convert_state(state,has_depth,wireframe,stencil,rs)||!vertex_layout(attributes,stride,attribute_limit,vertices)||
        !build_material_plan(*vs.entry,*ps.entry,result.material))return VK_ERROR_FEATURE_NOT_PRESENT;
    if(samples!=VK_SAMPLE_COUNT_1_BIT&&samples!=VK_SAMPLE_COUNT_2_BIT&&samples!=VK_SAMPLE_COUNT_4_BIT)
        return VK_ERROR_FEATURE_NOT_PRESENT;
    auto r=create_material_layout(d,result.material,result.descriptors);
    if(r!=VK_SUCCESS){result.destroy(d);return r;}
    VkPipelineLayoutCreateInfo li{};li.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    li.setLayoutCount=1;li.pSetLayouts=&result.descriptors;
    r=vkCreatePipelineLayout(d,&li,nullptr,&result.layout);
    if(r!=VK_SUCCESS){result.destroy(d);return r;}
    VkPipelineShaderStageCreateInfo shaders[2]{};
    for(auto& sh:shaders){sh.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;sh.pName="main";}
    shaders[0].stage=VK_SHADER_STAGE_VERTEX_BIT;shaders[0].module=vs.module;
    shaders[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;shaders[1].module=ps.module;
    VkPipelineVertexInputStateCreateInfo vi{};vi.sType=VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vi.vertexBindingDescriptionCount=vertices.count?1:0;vi.pVertexBindingDescriptions=vertices.count?&vertices.binding:nullptr;
    vi.vertexAttributeDescriptionCount=vertices.count;vi.pVertexAttributeDescriptions=vertices.attributes;
    VkPipelineViewportStateCreateInfo view{};view.sType=VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    view.viewportCount=view.scissorCount=1;
    VkPipelineMultisampleStateCreateInfo ms{};ms.sType=VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples=samples;
    VkPipelineColorBlendStateCreateInfo blend{};blend.sType=VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    blend.attachmentCount=1;blend.pAttachments=&rs.blend;
    const VkDynamicState dynamics[]{VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR,VK_DYNAMIC_STATE_BLEND_CONSTANTS,VK_DYNAMIC_STATE_STENCIL_REFERENCE};
    VkPipelineDynamicStateCreateInfo ds{};ds.sType=VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    ds.dynamicStateCount=4;ds.pDynamicStates=dynamics;
    VkGraphicsPipelineCreateInfo ci{};ci.sType=VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    ci.stageCount=2;ci.pStages=shaders;ci.pVertexInputState=&vi;ci.pInputAssemblyState=&rs.assembly;
    ci.pViewportState=&view;ci.pRasterizationState=&rs.raster;ci.pMultisampleState=&ms;
    ci.pDepthStencilState=&rs.depth;ci.pColorBlendState=&blend;ci.pDynamicState=&ds;
    ci.layout=result.layout;ci.renderPass=pass;
    r=vkCreateGraphicsPipelines(d,VK_NULL_HANDLE,1,&ci,nullptr,&result.handle);
    if(r!=VK_SUCCESS)result.destroy(d);
    return r;
}
struct DrawGeometry {
    VkBuffer vertices=VK_NULL_HANDLE,indices=VK_NULL_HANDLE;
    VkDeviceSize vertex_offset=0,index_offset=0;
    VkIndexType index_type=VK_INDEX_TYPE_UINT16;
    std::uint32_t count=0,first_index=0;
    std::int32_t base_vertex=0;
    bool expanded=false; // stream non-indexed, prodotto da xenos_expand_indices.hpp
};
struct DrawViewport {VkViewport viewport{};VkRect2D scissor{};};
// Clamp scissor al target; viewport deve conservare geometria esatta (non
// si ridimensiona per occultare uscite dai limiti). Empty è un no-op esplicito.
template<class Draw>
inline bool draw_viewport(const Draw& r,std::uint32_t width,std::uint32_t height,DrawViewport& out) {
    out={};if(!width||!height||width>INT32_MAX||height>INT32_MAX)return false;
    for(float f:r.viewport)if(!std::isfinite(f))return false;
    if(r.viewport[2]<=0||r.viewport[3]<=0)return false;
    out.viewport={r.viewport[0],r.viewport[1],r.viewport[2],r.viewport[3],0,1};
    const std::int64_t left=r.scissor.left,top=r.scissor.top,right=r.scissor.right,bottom=r.scissor.bottom;
    auto clip=[](std::int64_t a,std::int64_t max){return a<0?0:a>max?max:a;};
    auto l=clip(left,width),t=clip(top,height),rr=clip(right,width),b=clip(bottom,height);
    out.scissor.offset={std::int32_t(l),std::int32_t(t)};
    out.scissor.extent={std::uint32_t(rr>l?rr-l:0),std::uint32_t(b>t?b-t:0)};
    return true;
}
// Usa il render pass già aperto, descriptor set già aggiornato, risorse
// conservate fino al fence dal backend. Nessun aggiornamento in-flight.
template<class Draw>
inline bool record_draw(VkCommandBuffer cb,const Draw& r,const DrawPipeline& pipeline,
    VkDescriptorSet set,const DrawGeometry& geometry,std::uint32_t width,std::uint32_t height) {
    DrawViewport view{};
    if(!cb||!pipeline.handle||!pipeline.layout||!geometry.count||!draw_viewport(r,width,height,view))return false;
    if(!view.scissor.extent.width||!view.scissor.extent.height)return true;
    bool resources=false;for(auto f:pipeline.material.stages)resources|=f!=0;
    if(resources&&!set)return false;
    if(!geometry.expanded&&!geometry.indices)return false;
    if(geometry.expanded&&(!geometry.vertices||geometry.first_index||geometry.base_vertex))return false;
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline.handle);
    if(set)vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline.layout,0,1,&set,0,nullptr);
    vkCmdSetViewport(cb,0,1,&view.viewport);vkCmdSetScissor(cb,0,1,&view.scissor);
    vkCmdSetBlendConstants(cb,r.blendFactor);vkCmdSetStencilReference(cb,VK_STENCIL_FACE_FRONT_AND_BACK,r.stencilRef);
    if(geometry.vertices)vkCmdBindVertexBuffers(cb,0,1,&geometry.vertices,&geometry.vertex_offset);
    if(geometry.expanded)vkCmdDraw(cb,geometry.count,1,0,0);
    else {
        vkCmdBindIndexBuffer(cb,geometry.indices,geometry.index_offset,geometry.index_type);
        vkCmdDrawIndexed(cb,geometry.count,1,geometry.first_index,geometry.base_vertex,0);
    }
    return true;
}
}
