#pragma once
#include "Xbox360Section.hpp"
#include "Xbox360Model.hpp"
#include "Xbox360PlayerTexture.hpp"
#include <vector>

namespace jet2::xbox360::disc {
enum class StageExtraKind { Motion,PartKeys,Model,Texture };
struct StageExtraRecord { std::uint32_t group,index; StageExtraKind kind; const std::uint8_t* data;std::size_t size; };
// StageBin::KeepBackdropMotions ha dieci gruppi x cinque motion;
// LoadExtraModels ha venti gruppi coppie keys/model e 20..22 texture.
inline bool stage_extra_records(const void* data,std::size_t size,bool motions,std::vector<StageExtraRecord>& out) {
    SectionCursor top;
    if(!top.open(data,size))return false;
    std::vector<StageExtraRecord> next;
    SectionEntry outer{};std::uint32_t i=0;
    while(top.next(outer)){
        if(outer.payload && i<(motions?10u:23u)){
            SectionCursor child;if(!child.open(outer.payload,outer.size))return false;
            SectionEntry rec{};std::uint32_t j=0;
            auto cap=(!motions && i>=21)?10u:5u;
            auto kind=motions?StageExtraKind::Motion:(i>=20?StageExtraKind::Texture:((i&1)?StageExtraKind::Model:StageExtraKind::PartKeys));
            while(child.next(rec)){
                if(rec.payload && j<cap){
                    if (kind==StageExtraKind::PartKeys) {
                        View v(rec.payload,rec.size);std::uint32_t count=0;
                        if(rec.size%4 || !v.le32(0,count)||count>rec.size/4-1)return false;
                    } else if(kind==StageExtraKind::Texture){
                        PlayerTexturePlan p{};if(!player_texture_plan(rec.payload,rec.size,p))return false;
                    } else if(rec.size<(motions?8u:16u))return false;
                    next.push_back({i,j,kind,rec.payload,rec.size});
                }
                ++j;
            }
        }
        ++i;
    }
    out.swap(next);return true;
}

struct StageSetEntry {
    std::uint32_t kind,model,mode;
    const std::uint8_t* keys;
    std::size_t keysSize;
    const std::uint8_t* mesh;
    std::size_t meshSize;
};
struct StageSetTexture { const std::uint8_t* data;std::size_t size; };
struct StageSetPlan { std::vector<StageSetEntry> models;std::vector<StageSetTexture> textures; };
// StageBin::LoadModelSet: stream di record, non FileSection.
// [kind,model,extra,mode,textureCount,texture keys..., model section of extra bytes]
// kind=0 seguito da lista texture [size,payload], size=0 finale.
inline bool stage_modelset_plan(const void* data,std::size_t size,std::uint32_t modelCount,StageSetPlan& out) {
    View v(data,size);
    if (!v.fits(0,4)||size>64*1024*1024)return false;
    auto raw=static_cast<const std::uint8_t*>(data);
    StageSetPlan plan;
    std::size_t at=0;
    for(;;){
        std::uint32_t kind=0,model=0,extra=0,mode=0,count=0;
        if(!v.le32(at,kind))return false;
        if(!kind){at+=4;break;}
        if(kind>4||plan.models.size()>=modelCount||!v.fits(at,20)||
            !v.le32(at+4,model)||!v.le32(at+8,extra)||!v.le32(at+12,mode)||!v.le32(at+16,count)||
            model>=modelCount||mode>2||!v.array(at+20,count,4))return false;
        auto meshAt=at+20+std::size_t(count)*4;
        if(!v.fits(meshAt,extra))return false;
        plan.models.push_back({kind,model,mode,raw+at+16,4+std::size_t(count)*4,raw+meshAt,extra});
        at=meshAt+extra;
    }
    for(;;){
        std::uint32_t n=0;if(!v.le32(at,n))return false;
        at+=4;if(!n)break;
        if(plan.textures.size()>=100||!v.fits(at,n))return false;
        PlayerTexturePlan texture{};
        if(!player_texture_plan(raw+at,n,texture))return false;
        plan.textures.push_back({raw+at,n});at+=n;
    }
    out=std::move(plan);return true;
}
} // namespace jet2::xbox360::disc
