#include "xenos_expand_indices.hpp"
#include <array>
#include <cstdio>
using namespace jet2::xbox360::graphics;
constexpr bool bounds() {
    ExpansionPlan plan{};
    constexpr std::uint32_t indices[]={0,0,1,3,2,3,0,2};
    return plan_expansion(128,4,32,indices,8,2,6,0,false,192,plan)&&plan.bytes==192&&plan.vertices==6&&
        !plan_expansion(127,4,32,indices,8,2,6,0,false,192,plan)&&
        !plan_expansion(128,4,32,indices,8,2,7,0,false,224,plan)&&
        !plan_expansion(128,4,32,indices,8,2,6,-1,false,192,plan)&&
        !plan_expansion(128,4,32,indices,8,2,6,1,false,192,plan)&&
        !plan_expansion(128,4,32,indices,8,2,6,0,true,192,plan)&&
        !plan_expansion(128,4,32,indices,8,2,6,0,false,191,plan);
}
static_assert(bounds());
int main() {
    std::array<float,4*8> src{};
    for(unsigned i=0;i<src.size();++i)src[i]=float(i);
    std::array<float,6*8> dst{};
    constexpr std::uint32_t indices[]={0,0,2,4,3,4,1,3}; // first=2, base=-1
    constexpr unsigned expected[]={1,3,2,3,0,2};
    ExpansionPlan plan{};
    if(!expand_indexed_vertices(src.data(),sizeof(src),4,32,indices,8,2,6,-1,false,dst.data(),sizeof(dst),plan))return 1;
    for(unsigned i=0;i<6;++i)for(unsigned j=0;j<8;++j)
        if(dst[i*8+j]!=src[expected[i]*8+j])return 2;
    if(expand_indexed_vertices(src.data(),sizeof(src),4,32,indices,8,2,6,-1,false,src.data(),sizeof(src),plan))return 3;
    if(plan.bytes||plan.vertices)return 4;
    std::puts("PASS: expand native vertex streams; first/baseVertex, bounds, alias/VertexIndex refusal");
    return 0;
}
