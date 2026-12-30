#include "xenos_shader_cache.hpp"
#include <cassert>
using namespace jet2::xbox360::graphics;
constexpr XenosShaderEntry vs{0,0,0,0,1,1,{2,255,255,255},nullptr,0};
constexpr XenosShaderEntry ps{0,0,0,1,2,3,{2,3,255,255},nullptr,0};
constexpr XenosShaderEntry conflict{0,0,0,1,2,1,{1,255,255,255},nullptr,0};
constexpr bool test() {
    MaterialPlan p{};
    if(!build_material_plan(vs,ps,p)) return false;
    if(p.stages[0]!=VK_SHADER_STAGE_VERTEX_BIT||p.stages[1]!=VK_SHADER_STAGE_FRAGMENT_BIT||
       p.stages[2]!=(VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT)||
       p.stages[3]!=VK_SHADER_STAGE_FRAGMENT_BIT||p.stages[4]!=0||
       p.sampler_for_texture[0]!=2||p.sampler_for_texture[1]!=3)return false;
    return !build_material_plan(vs,conflict,p)&&!build_material_plan(ps,vs,p);
}
static_assert(test(),"plan");
static_assert(source_hash("hello",5)==UINT64_C(0xa430d84680aabd0b),"fnv");
static_assert(source_crc32("123456789",9)==UINT32_C(0xcbf43926),"crc");
int main(){assert(test());}
