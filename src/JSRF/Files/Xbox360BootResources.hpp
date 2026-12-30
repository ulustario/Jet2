#pragma once
#include "Xbox360Map.hpp"

namespace jet2::xbox360::disc {
// Progress.dat: tre model section e una motion, direttamente nella radice.
struct ProgressPlan { MapSpan models[3];MapSpan motion; };
inline bool progress_plan(const void* data,std::size_t size,ProgressPlan& out) {
    SectionCursor s;
    if(!s.open(data,size)||s.remaining()!=4)return false;
    ProgressPlan p{};
    SectionEntry e{};
    for(std::size_t i=0;i<4;++i){
        if(!s.next(e))return false;
        if(e.payload){
            if(e.size<(i==3?8u:16u))return false;
            if(i==3)p.motion={e.payload,e.size};
            else p.models[i]={e.payload,e.size};
        }
    }
    // CProgress::DrawListDefault e Exec0Default li dereferenziano senza null.
    if(!p.models[0].data||!p.models[1].data||!p.motion.data)return false;
    out=p;return true;
}
// Font jetfont.dat (6 texture non vuote) e Logo*.dat (2 slot, 0xFFFFFFFF
// per quello assente): medesimo FileSection, payload raw.
template<std::size_t N>
bool boot_texture_plan(const void* data,std::size_t size,bool allowEmpty,MapSpan (&out)[N]){
    SectionCursor s;
    if(!s.open(data,size)||s.remaining()!=N)return false;
    MapSpan spans[N]{};
    for(std::size_t i=0;i<N;++i){
        SectionEntry e{};if(!s.next(e))return false;
        if(!e.payload){if(!allowEmpty)return false;continue;}
        PlayerTexturePlan t{};if(!player_texture_plan(e.payload,e.size,t))return false;
        spans[i]={e.payload,e.size};
    }
    for(std::size_t i=0;i<N;++i)out[i]=spans[i];
    return true;
}
inline bool sprnorm_model_flat(std::size_t i){
    return i==5||i==6||i==7||i==8||i==9||i==0xB||
        (i>=0x1C&&i<=0x38)||(i>=0x3A&&i<=0x49)||(i>=0x4B&&i<=0x68)||
        (i>=0x6C&&i<=0x7A)||(i>=0x7C&&i<=0x80)||i==0x94||i==0x95||
        (i>=0x97&&i<=0x9B)||i==0x9E||(i>=0xA1&&i<=0xA6)||(i>=0xF4&&i<=0xF9)||
        i==0xFB||i==0xFC||i==0xFD||i==0x103;
}
inline bool sprnorm_model_skin(std::size_t i){
    return i==0x3A||i==0x90||i==0x96||i==0xFB||i==0xFC||i==0xFD||i==0x103;
}
inline bool sprnorm_model_texture1(std::size_t i){
    return i==0||i==2||i==3||i==4||i==0xEE||i==0xF0;
}
inline bool sprnorm_model_mode5(std::size_t i){
    return i==0x3A||i==0xFB||i==0xFC||i==0xFD||i==0x103;
}
} // namespace jet2::xbox360::disc
