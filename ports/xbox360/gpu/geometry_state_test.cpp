#include "xenos_render_state.hpp"
#include "geometry_pixels.hpp"
using namespace jet2::xbox360::graphics;
constexpr bool mapping() {
    SceneState fixture{};
    RenderState state{};
    if(!convert_state(fixture,true,false,42,state))return false;
    if(state.assembly.topology!=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST||state.raster.frontFace!=VK_FRONT_FACE_CLOCKWISE||
        !state.depth.depthWriteEnable||state.depth.depthCompareOp!=VK_COMPARE_OP_LESS||state.depth.front.reference!=42||
        state.blend.blendEnable||state.blend.colorWriteMask!=15)return false;
    fixture.blendEnable=1;fixture.srcColour=4;fixture.dstColour=5;fixture.srcAlpha=1;fixture.dstAlpha=5;fixture.depthWrite=0;
    if(!convert_state(fixture,true,false,0,state)||state.depth.depthWriteEnable||
       state.blend.srcColorBlendFactor!=VK_BLEND_FACTOR_SRC_ALPHA||state.blend.dstColorBlendFactor!=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA)
        return false;
    if(convert_state(fixture,false,false,0,state))return false;
    fixture.srcColour=13;
    if(convert_state(fixture,true,false,0,state))return false;
    fixture.srcColour=4;fixture.wireframe=1;
    return !convert_state(fixture,true,false,0,state)&&convert_state(fixture,true,true,0,state);
}
constexpr bool layouts() {
    VertexLayout layout{};
    if(!vertex_layout(0x8011,48,16,layout)||layout.count!=3||layout.attributes[2].location!=2||layout.attributes[2].offset!=32)return false;
    return !vertex_layout(0x8011,32,16,layout)&&!vertex_layout(0x8011,48,2,layout);
}
constexpr bool indices() {
    IndexInfo info{};
    constexpr std::uint32_t small[]={0,65535},big[]={0,65536},bad[]={0,7};
    std::uint16_t out[2]{};
    return index_info(small,2,65536,info)&&info.type==VK_INDEX_TYPE_UINT16&&info.bytes==4&&
        narrow_indices(small,2,65536,out,2)&&out[1]==65535&&
        index_info(big,2,65537,info)&&info.type==VK_INDEX_TYPE_UINT32&&info.bytes==8&&
        !narrow_indices(big,2,65537,out,2)&&!index_info(bad,2,7,info);
}
constexpr auto raster(bool no_depth=false,bool wrong_write=false,bool no_blend=false) {
    std::array<std::uint8_t,64*64*4> result{};
    for(unsigned y=0;y<64;++y)for(unsigned x=0;x<64;++x) {
        const auto p=scene_pixel(x,y,no_depth,wrong_write,no_blend);
        for(unsigned c=0;c<4;++c)result[(y*64+x)*4+c]=p[c];
    }return result;
}
constexpr auto good=raster(),bad_depth=raster(true),bad_write=raster(false,true),bad_blend=raster(false,false,true);
constexpr auto verdict=check_scene(good.data(),good.size());
static_assert(mapping());static_assert(layouts());static_assert(indices());
static_assert(verdict.errors==0&&verdict.checked>2000);
static_assert(check_scene(bad_depth.data(),bad_depth.size()).errors>0);
static_assert(check_scene(bad_write.data(),bad_write.size()).errors>0);
static_assert(check_scene(bad_blend.data(),bad_blend.size()).errors>0);
static_assert(scene_pixel(20,20)[1]==255); // verde vicino resiste al rosso
static_assert(scene_pixel(30,30)[0]==128&&scene_pixel(30,30)[1]==127); // blu + verde
static_assert(scene_pixel(50,50)[1]==255&&scene_pixel(50,50)[2]==255); // giallo passa
int main(){return verdict.errors?1:0;}
