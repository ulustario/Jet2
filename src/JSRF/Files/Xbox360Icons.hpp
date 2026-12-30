#pragma once
#include "Xbox360BootResources.hpp"
namespace jet2::xbox360::disc {
struct IconPlan { MapSpan textures[2], keys[3], models[3]; };
inline bool icon_plan(const void* data,std::size_t size,IconPlan& out){
    SectionCursor top;if(!top.open(data,size)||top.remaining()!=3)return false;
    IconPlan p{};
    for(unsigned group=0;group<3;++group){
        SectionEntry e{};if(!top.next(e)||!e.payload)return false;
        if(group==0){if(!boot_texture_plan(e.payload,e.size,true,p.textures))return false;continue;}
        SectionCursor inner;if(!inner.open(e.payload,e.size)||inner.remaining()!=3)return false;
        for(unsigned i=0;i<3;++i){
            SectionEntry rec{};if(!inner.next(rec))return false;
            if(!rec.payload)continue;
            if(group==1){std::uint32_t count=0;if(rec.size%4||!View(rec.payload,rec.size).le32(0,count)||count>rec.size/4-1)return false;p.keys[i]={rec.payload,rec.size};}
            else {if(rec.size<16)return false;p.models[i]={rec.payload,rec.size};}
        }
    }
    out=p;return true;
}
inline bool ending_texture_plan(const void* data,std::size_t size,MapSpan (&out)[5]){
    SectionCursor s;if(!s.open(data,size)||s.remaining()>5)return false;
    MapSpan spans[5]{};
    for(unsigned i=0;s.remaining();++i){
        SectionEntry rec{};if(!s.next(rec))return false;
        if(rec.payload){PlayerTexturePlan t{};if(!player_texture_plan(rec.payload,rec.size,t))return false;spans[i]={rec.payload,rec.size};}
    }
    for(unsigned i=0;i<5;++i)out[i]=spans[i];
    return true;
}
} // namespace jet2::xbox360::disc
