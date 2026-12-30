#pragma once
#include "Xbox360Objects.hpp"
namespace jet2::xbox360::disc {
inline unsigned enemy_model_flag_count(unsigned id){
    constexpr unsigned counts[]={2,13,5,3,3,5,5,7,4,4,5,10,8,6,0,2,5,4,4,16,4,6,6,1};
    return id<24?counts[id]:0;
}
inline bool enemy_bin_plan(const void* data,std::size_t size,MapPlan& out){
    constexpr MapKind kinds[]={MapKind::PartKeys,MapKind::Motion,MapKind::Opaque};
    return map_plan_typed(data,size,kinds,3,out);
}
inline bool enemy_dat_plan(const void* data,std::size_t size,unsigned id,MapPlan& out){
    View v(data,size);std::uint32_t tex=0,modelField=0,model=0;
    auto maxModels=enemy_model_flag_count(id);
    if(!maxModels||!v.le32(0x10,tex)||!v.le32(0x14,modelField)||!v.le32(modelField,model)||
        tex<0x18||modelField<0x18||model<0x18||tex==model||modelField==tex||modelField==model||
        !v.fits(tex,16)||!v.fits(model,16))return false;
    MapPlan p;
    for(unsigned group=0;group<2;++group){
        auto at=group?model:tex;
        std::size_t end=size;
        auto other=group?tex:model;
        if(other>at&&other<end)end=other;
        if(modelField>at&&modelField<end)end=modelField;
        if(modelField<at&&modelField+4>at)return false;
        SectionCursor s;
        if(!s.open(static_cast<const std::uint8_t*>(data)+at,end-at)||s.remaining()>(group?maxModels:65536u))return false;
        MapGroup g{group?MapKind::Model:MapKind::Texture,{}};
        SectionEntry rec{};
        while(s.next(rec)){
            if(rec.payload){
                if(group){if(rec.size<0x90)return false;}
                else {PlayerTexturePlan t{};if(!player_texture_plan(rec.payload,rec.size,t))return false;}
            }
            g.entries.push_back({rec.payload,rec.size});
        }
        p.groups.push_back(std::move(g));
    }
    out=std::move(p);return true;
}
} // namespace jet2::xbox360::disc
