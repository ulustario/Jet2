#pragma once
#include "Xbox360Section.hpp"
#include "Xbox360Model.hpp"
#include "Xbox360PlayerTexture.hpp"

namespace jet2::xbox360::disc {
enum class MapKind { PartKeys,Motion,Table,Texture,Model,Opaque };
struct MapSpan { const std::uint8_t* data=nullptr;std::size_t size=0; };
struct MapGroup { MapKind kind; std::vector<MapSpan> entries; };
struct MapPlan { std::vector<MapGroup> groups; };
// readMap .bin: 3 tabelle. .dat: texture e modelli. Mantiene slot vuoti,
// perché i chiamanti FileGet usano l'indice dell'entry, non il numero di payload.
inline bool map_plan_typed(const void* data,std::size_t size,const MapKind* kinds,std::size_t groups,MapPlan& out) {
    SectionCursor top;
    if(!top.open(data,size)||top.remaining()!=groups)return false;
    MapPlan p;SectionEntry outer{};std::size_t i=0;
    while(top.next(outer)){
        if(!outer.payload)return false;
        SectionCursor inner;
        if(!inner.open(outer.payload,outer.size)||inner.remaining()>65536)return false;
        auto kind=kinds[i];
        MapGroup group{kind,{}};group.entries.reserve(inner.remaining());
        SectionEntry rec{};
        while(inner.next(rec)){
            if(rec.payload){
                View v(rec.payload,rec.size);
                if(kind==MapKind::PartKeys){
                    std::uint32_t count=0;if(rec.size%4||!v.le32(0,count)||count>rec.size/4-1)return false;
                }else if(kind==MapKind::Texture){
                    PlayerTexturePlan t{};if(!player_texture_plan(rec.payload,rec.size,t))return false;
                }else if(kind==MapKind::Table){
                    if(rec.size%4)return false;
                }else if(kind!=MapKind::Opaque&&rec.size<(kind==MapKind::Motion?8u:16u))return false;
                group.entries.push_back({rec.payload,rec.size});
            }else group.entries.push_back({});
        }
        p.groups.push_back(std::move(group));++i;
    }
    out=std::move(p);return true;
}
inline bool map_plan(const void* data,std::size_t size,bool bin,MapPlan& out,bool includeTables=true,bool garageDat=false,bool peopleBin=false){
    MapKind kinds[3]{};
    const std::size_t groups=((bin&&includeTables)||(!bin&&garageDat))?3:2;
    for(std::size_t i=0;i<groups;++i)kinds[i]=bin?(i==0?MapKind::PartKeys:((i==1||peopleBin)?MapKind::Motion:MapKind::Table)):((i==0||(garageDat&&i==1))?MapKind::Texture:MapKind::Model);
    return map_plan_typed(data,size,kinds,groups,out);
}
// I soli consumer di FileGet(eFILETYPE_MAP,...,3,...) identificati:
// stage00[0] = 24 personaggi x 7 float; stage00[6] = 39 RoboyMenuRecord
// di quattro DWORD/int; altri slot path sono D3DVECTOR[] (tre float).
enum class MapTableKind { CharacterStats,RoboyMenu,Path };
inline bool map_table_kind(std::uint32_t mapId,std::size_t index,MapTableKind &kind) {
    if(mapId>5)return false;
    if(mapId==0 && index==0){kind=MapTableKind::CharacterStats;return true;}
    if(mapId==0 && index==6){kind=MapTableKind::RoboyMenu;return true;}
    // Indice path = minor+1 nei due consumer. Slot zero non usati fuori stage00.
    if(index>=1 && index<=6){kind=MapTableKind::Path;return true;}
    return false;
}
inline std::size_t map_path_min_points(std::uint32_t mapId,std::size_t index) {
    // SharedTables.cpp: g_iStageIndexToId e g_stagePathCounts.
    if(mapId==1&&(index==2||index==3))return 45;
    if(mapId==2&&index==3)return 45;
    if(mapId==2&&index==4)return 50;
    if(mapId==3&&index>=2&&index<=4)return 45;
    return 0;
}
inline std::uint8_t* copy_map_table(std::uint32_t mapId,std::size_t index,const void* data,std::size_t size) {
    MapTableKind kind{};
    if(!map_table_kind(mapId,index,kind)||!size||size>64*1024*1024)return nullptr;
    View v(data,size);
    if(!v.fits(0,size))return nullptr;
    if(kind==MapTableKind::CharacterStats){
        if(size%4||size<24*7*4)return nullptr;
    }else if(kind==MapTableKind::RoboyMenu){
        if(size%16||size<39*16)return nullptr;
        for(std::size_t i=0;i<39;++i){
            std::int32_t id=0,page=0;
            if(!v.integer(i*16+4,Order::Little,id)||!v.integer(i*16+12,Order::Little,page)||
                id<0||id>=14||page< -1||page>=17)return nullptr;
        }
    }else{
        if(size%12||size/12<map_path_min_points(mapId,index))return nullptr;
    }
    auto out=static_cast<std::uint8_t*>(::operator new(size));
    if(!out)return nullptr;
    // Gli array sono esclusivamente campi scalari 32-bit documentati; niente
    // stringhe, flag byte, texture o puntatori da convertire automaticamente.
    for(std::size_t i=0;i<size;i+=4){
        std::uint32_t x=0;v.le32(i,x);std::memcpy(out+i,&x,4);
    }
    return out;
}
} // namespace jet2::xbox360::disc
