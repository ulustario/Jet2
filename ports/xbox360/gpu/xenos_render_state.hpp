// Conversione della struttura gpu::State di host/gpu.h in Vulkan 1.0.
#pragma once
#include <vulkan/vulkan.h>
#include <cstdint>
#include <cstddef>
namespace jet2::xbox360::graphics {
struct RenderState {
    VkPipelineInputAssemblyStateCreateInfo assembly{};
    VkPipelineRasterizationStateCreateInfo raster{};
    VkPipelineDepthStencilStateCreateInfo depth{};
    VkPipelineColorBlendAttachmentState blend{};
};
// Template: evita windows.h nel target xsdk e consente di passare gpu::State
// senza duplicarne layout binario. State è un valore, non un file su disco.
template<class State>
constexpr bool convert_state(const State& s,bool has_depth,bool wireframe_supported,std::uint8_t reference,RenderState& out) {
    constexpr VkPrimitiveTopology topologies[]={VK_PRIMITIVE_TOPOLOGY_POINT_LIST,VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
        VK_PRIMITIVE_TOPOLOGY_LINE_STRIP,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP};
    constexpr VkBlendFactor factors[]={VK_BLEND_FACTOR_ZERO,VK_BLEND_FACTOR_ONE,VK_BLEND_FACTOR_SRC_COLOR,
        VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR,VK_BLEND_FACTOR_SRC_ALPHA,VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        VK_BLEND_FACTOR_DST_ALPHA,VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA,VK_BLEND_FACTOR_DST_COLOR,VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR,
        VK_BLEND_FACTOR_SRC_ALPHA_SATURATE,VK_BLEND_FACTOR_CONSTANT_COLOR,VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR};
    if(s.topology>=5||s.cull>=3||s.srcColour>=13||s.dstColour>=13||s.srcAlpha>=13||s.dstAlpha>=13||
       s.blendOp>=5||s.writeMask>15||s.depthFunc>=8||s.stencilFail>=8||s.stencilDepthFail>=8||s.stencilPass>=8||s.stencilFunc>=8||
       ((s.depthEnable||s.stencilEnable)&&!has_depth)||(s.wireframe&&!wireframe_supported))return false;
    out={};
    out.assembly.sType=VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    out.assembly.topology=topologies[s.topology];
    out.raster.sType=VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    out.raster.polygonMode=s.wireframe?VK_POLYGON_MODE_LINE:VK_POLYGON_MODE_FILL;
    out.raster.cullMode=s.cull==1?VK_CULL_MODE_FRONT_BIT:s.cull==2?VK_CULL_MODE_BACK_BIT:VK_CULL_MODE_NONE;
    out.raster.frontFace=VK_FRONT_FACE_CLOCKWISE; // convenzione D3D / Jet2
    out.raster.depthBiasEnable=s.depthBias!=0;out.raster.depthBiasConstantFactor=float(s.depthBias);out.raster.lineWidth=1;
    out.depth.sType=VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    out.depth.depthTestEnable=s.depthEnable!=0;out.depth.depthWriteEnable=s.depthEnable&&s.depthWrite;
    out.depth.depthCompareOp=static_cast<VkCompareOp>(s.depthFunc);
    out.depth.stencilTestEnable=s.stencilEnable!=0;
    out.depth.front.failOp=static_cast<VkStencilOp>(s.stencilFail);
    out.depth.front.depthFailOp=static_cast<VkStencilOp>(s.stencilDepthFail);
    out.depth.front.passOp=static_cast<VkStencilOp>(s.stencilPass);
    out.depth.front.compareOp=static_cast<VkCompareOp>(s.stencilFunc);
    out.depth.front.compareMask=s.stencilRead;out.depth.front.writeMask=s.stencilWrite;
    out.depth.front.reference=reference;out.depth.back=out.depth.front;
    out.blend.blendEnable=s.blendEnable!=0;
    out.blend.srcColorBlendFactor=factors[s.srcColour];out.blend.dstColorBlendFactor=factors[s.dstColour];
    out.blend.srcAlphaBlendFactor=factors[s.srcAlpha];out.blend.dstAlphaBlendFactor=factors[s.dstAlpha];
    out.blend.colorBlendOp=out.blend.alphaBlendOp=static_cast<VkBlendOp>(s.blendOp);
    out.blend.colorWriteMask=s.writeMask;
    return true;
}
struct VertexLayout {
    VkVertexInputBindingDescription binding{};
    VkVertexInputAttributeDescription attributes[16]{};
    unsigned count=0;
};
constexpr bool vertex_layout(std::uint16_t mask,unsigned stride,unsigned limit,VertexLayout& out) {
    out={};
    // DXC assegna location dense; un float4 per input ATTRn, come Jet2.
    for(unsigned i=0;i<16;++i) {
        if(!(mask&(1u<<i)))continue;
        if(out.count>=limit)return false;
        const auto n=out.count++;
        out.attributes[n]={n,0,VK_FORMAT_R32G32B32A32_SFLOAT,n*16};
    }
    if(stride!=out.count*16)return false;
    out.binding={0,stride,VK_VERTEX_INPUT_RATE_VERTEX};
    return true;
}
struct IndexInfo { VkIndexType type=VK_INDEX_TYPE_UINT16; std::size_t bytes=0; };
constexpr bool index_info(const std::uint32_t* indices,std::size_t count,std::uint32_t vertex_count,IndexInfo& out) {
    out={};
    if(!indices||!count||!vertex_count||count>SIZE_MAX/4)return false;
    for(std::size_t i=0;i<count;++i) {
        if(indices[i]>=vertex_count)return false;
        if(indices[i]>0xffff)out.type=VK_INDEX_TYPE_UINT32;
    }
    const std::size_t unit=out.type==VK_INDEX_TYPE_UINT16?2:4;
    if(count>SIZE_MAX/unit)return false;
    out.bytes=count*unit;
    return true;
}
constexpr bool narrow_indices(const std::uint32_t* indices,std::size_t count,std::uint32_t vertex_count,std::uint16_t* out,std::size_t capacity) {
    IndexInfo info{};
    if(!out||capacity<count||!index_info(indices,count,vertex_count,info)||info.type!=VK_INDEX_TYPE_UINT16)return false;
    // Valori host nativi, non byte di asset; il backend fetch imposta endian.
    for(std::size_t i=0;i<count;++i)out[i]=static_cast<std::uint16_t>(indices[i]);
    return true;
}
}
