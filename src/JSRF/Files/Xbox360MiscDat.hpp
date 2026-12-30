#pragma once
#include "Xbox360Map.hpp"
namespace jet2::xbox360::disc {
// Misc.dat otto sezioni, capienze delle tabelle fisse (FileManager.hpp).
struct MiscDatPlan {std::vector<MapSpan> groups[8];};
inline bool misc_dat_plan(const void* data,std::size_t size,MiscDatPlan& out){
    constexpr unsigned max[]={3,10,18,18,1,1,1,1};
    SectionCursor top;if(!top.open(data,size)||top.remaining()>8)return false;
    MiscDatPlan p{};unsigned group=0;SectionEntry outer{};
    while(top.next(outer)){
        if(outer.payload){
            SectionCursor s;
            if(!s.open(outer.payload,outer.size)||s.remaining()>max[group])return false;
            SectionEntry rec{};
            while(s.next(rec)){
                if(rec.payload){
                    if(group<2){PlayerTexturePlan t{};if(!player_texture_plan(rec.payload,rec.size,t))return false;}
                    else if(group%2==0){
                        std::uint32_t count=0;if(rec.size%4||!View(rec.payload,rec.size).le32(0,count)||count>rec.size/4-1)return false;
                    }else if(rec.size<0x90)return false;
                }
                p.groups[group].push_back({rec.payload,rec.size});
            }
        }
        ++group;
    }
    out=std::move(p);return true;
}
inline bool misc_model_outline(unsigned i){return i==0||i==1||i==4||i==0xF||i==0x11;}
inline bool misc_model_skin(unsigned i){return (i>=4&&i<=10)||i==0x10;}
inline int misc_model_mode(unsigned i){return misc_model_skin(i)?5:(i==2?-1:2);}
} // namespace jet2::xbox360::disc
