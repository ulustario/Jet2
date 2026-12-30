#pragma once
#include "Xbox360Map.hpp"
namespace jet2::xbox360::disc {
struct MissionTagRecord {
    std::uint32_t index,size,type,unused;
    float matrix[16];
    MapSpan mesh;
};
inline bool mission_dat_plan(const void* data,std::size_t size,std::uint32_t count,std::vector<MissionTagRecord>& out){
    View v(data,size);
    if(count>65536)return false;
    std::vector<MissionTagRecord> plan;
    std::vector<bool> used(count,false);
    std::size_t at=0;
    for(;;){
        std::int32_t index=0;
        if(!v.integer(at,Order::Little,index))return false;
        if(index<0){out=std::move(plan);return true;}
        MissionTagRecord r{};r.index=static_cast<std::uint32_t>(index);
        if(r.index>=count||used[r.index]||!v.fits(at,0x50)||
            !v.le32(at+4,r.size)||r.size<0x60||!v.fits(at,r.size)||
            !v.le32(at+8,r.type)||!v.le32(at+12,r.unused))return false;
        for(unsigned j=0;j<16;++j)if(!v.f32(at+16+j*4,r.matrix[j]))return false;
        if(r.size<0x60+0x80)return false;
        r.mesh={static_cast<const std::uint8_t*>(data)+at+0x50,r.size-0x50};
        // Una mesh batch usa il primo ModelNode; gli offset sono relativi alla sezione.
        used[r.index]=true;plan.push_back(r);at+=r.size;
    }
}
} // namespace jet2::xbox360::disc
