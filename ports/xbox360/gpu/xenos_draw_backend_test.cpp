#include "xenos_draw_backend.hpp"
#include "../../../host/gpu.h"
#include <cassert>
using namespace jet2::xbox360::graphics;
int main() {
    gpu::Sampler sampler{};sampler.address[0]=gpu::ADDRESS_WRAP;sampler.address[1]=gpu::ADDRESS_CLAMP;
    sampler.minLinear=sampler.magLinear=1;sampler.maxLod=12;VkSamplerCreateInfo si{};
    assert(sampler_info(sampler,false,si)&&si.addressModeV==VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE&&si.minFilter==VK_FILTER_LINEAR);
    sampler.anisotropic=1;sampler.maxAnisotropy=4;
    sampler.minLinear=sampler.magLinear=sampler.mipLinear=0;
    assert(!sampler_info(sampler,false,si)&&sampler_info(sampler,true,si));
    assert(si.minFilter==VK_FILTER_LINEAR&&si.magFilter==VK_FILTER_LINEAR&&si.mipmapMode==VK_SAMPLER_MIPMAP_MODE_LINEAR);
    sampler.address[1]=gpu::ADDRESS_BORDER;sampler.border[0]=.5f;assert(!sampler_info(sampler,true,si));
    gpu::Draw draw{};draw.viewport[0]=0;draw.viewport[1]=0;draw.viewport[2]=128;draw.viewport[3]=72;
    draw.scissor={-12,-10,140,68};DrawViewport view{};
    assert(draw_viewport(draw,128,72,view)&&view.scissor.offset.x==0&&view.scissor.extent.width==128&&view.scissor.extent.height==68);
    draw.scissor={-12,-10,-1,-1};assert(draw_viewport(draw,128,72,view)&&view.scissor.extent.width==0);
    // Istanzia firme per verificare l'interfaccia vera, non una replica locale.
    [[maybe_unused]] auto record=&record_draw<gpu::Draw>;
    [[maybe_unused]] auto pipeline=&create_draw_pipeline<gpu::State>;
}
