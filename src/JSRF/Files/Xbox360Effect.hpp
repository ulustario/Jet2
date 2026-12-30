#pragma once
#include "Xbox360Map.hpp"
namespace jet2::xbox360::disc {
// Effetti usano entry inline: FileSectionEntry seguito dal payload; next
// relativo alla sezione interna oppure alla radice per le catene esterne.
enum class EffectKind {Texture,Model,PartKeys,Motion};
struct EffectRecordPlan { std::vector<MapSpan> params,textures,models; };
struct EffectBinRecordPlan { std::vector<MapSpan> keys,motions; };
struct EffectDatPlan { std::vector<MapSpan> stageTextures;std::vector<EffectRecordPlan> records; };
inline bool effect_inline(const void* data,std::size_t size,EffectKind kind,std::vector<MapSpan>& out){
    View v(data,size);std::uint32_t count=0;if(!v.fits(0,16)||!v.le32(4,count)||count>65536)return false;
    auto raw=static_cast<const std::uint8_t*>(data);
    std::vector<MapSpan> p;std::size_t at=16;
    for(std::uint32_t i=0;i<count;++i){
        std::uint32_t next=0,payload=0;
        if(!v.fits(at,16)||!v.le32(at+4,next)||!v.le32(at+8,payload))return false;
        auto begin=at+16;
        // I parser originali ignorano offset; i payload sono fisicamente inline.
        if(!v.fits(begin,payload)||(i+1<count&&(next<begin+payload||!v.fits(next,16))))return false;
        if(payload){
            switch(kind){
            case EffectKind::Texture:{PlayerTexturePlan t{};if(!player_texture_plan(raw+begin,payload,t))return false;break;}
            case EffectKind::Model:if(payload<0x90)return false;break;
            case EffectKind::PartKeys:{std::uint32_t n=0;if(payload%4||!View(raw+begin,payload).le32(0,n)||n>payload/4-1)return false;break;}
            case EffectKind::Motion:if(payload<8)return false;break;
            }
            p.push_back({raw+begin,payload});
        }else p.push_back({});
        at=next;
    }
    out=std::move(p);return true;
}
inline bool effect_params(const void* data,std::size_t size,std::vector<MapSpan>& out){
    View v(data,size);std::uint32_t count=0;
    if(!v.le32(4,count)||!count||count>4096||!v.array(8,count,0x670))return false;
    auto raw=static_cast<const std::uint8_t*>(data);std::vector<MapSpan> p;
    for(std::size_t i=0;i<count;++i)p.push_back({raw+12+i*0x670,0x66C});
    out=std::move(p);return true;
}
inline bool effect_outer(const void* data,std::size_t size,std::size_t at,bool last,MapSpan& payload,std::size_t& next){
    View v(data,size);std::uint32_t n=0;
    if(!v.fits(at,16)||!v.le32(at+4,n))return false;
    if(!last){if(n<at+16||!v.fits(n,16))return false;}
    else if(!n)n=static_cast<std::uint32_t>(size);
    else if(n<at+16||n>size)return false;
    payload={static_cast<const std::uint8_t*>(data)+at+16,n-at-16};next=n;return true;
}
inline bool effect_dat_plan(const void* data,std::size_t size,bool hasStageTextures,std::size_t records,EffectDatPlan& out){
    if(!records||records>137||size>64*1024*1024)return false;
    View v(data,size);if(!v.fits(0,16))return false;
    std::size_t at=16,next=0;MapSpan payload;EffectDatPlan p;
    if(hasStageTextures){
        if(!effect_outer(data,size,at,false,payload,next)||!effect_inline(payload.data,payload.size,EffectKind::Texture,p.stageTextures)||p.stageTextures.size()!=2)return false;
        at=next;
    }
    for(std::size_t i=0;i<records;++i){
        EffectRecordPlan r;
        // CopyEffectRecords(current outer + 0x30): saltare i due header interni.
        if(!effect_outer(data,size,at,false,payload,next)||payload.size<32||!effect_params(payload.data+32,payload.size-32,r.params))return false;
        at=next;
        if(!effect_outer(data,size,at,false,payload,next)||!effect_inline(payload.data,payload.size,EffectKind::Texture,r.textures))return false;
        at=next;
        if(!effect_outer(data,size,at,i+1==records,payload,next)||!effect_inline(payload.data,payload.size,EffectKind::Model,r.models))return false;
        at=next;
        p.records.push_back(std::move(r));
    }
    out=std::move(p);return true;
}
inline bool effect_bin_plan(const void* data,std::size_t size,std::size_t records,std::vector<EffectBinRecordPlan>& out){
    if(!records||records>137||size>64*1024*1024)return false;
    std::size_t at=16,next=0;MapSpan payload;std::vector<EffectBinRecordPlan> p;
    for(std::size_t i=0;i<records;++i){
        EffectBinRecordPlan r;
        if(!effect_outer(data,size,at,false,payload,next)||!effect_inline(payload.data,payload.size,EffectKind::PartKeys,r.keys))return false;
        at=next;
        if(!effect_outer(data,size,at,i+1==records,payload,next)||!effect_inline(payload.data,payload.size,EffectKind::Motion,r.motions))return false;
        at=next;p.push_back(std::move(r));
    }
    out=std::move(p);return true;
}
inline bool effect_params_native(MapSpan r,void* dest){
    View v(r.data,r.size);if(!dest||r.size!=0x66C||!v.fits(0,r.size))return false;
    std::memcpy(dest,r.data,r.size);
    for(auto range:{std::pair<unsigned,unsigned>{0x100,0x124},{0x13C,0x20C},{0x210,0x2E0},{0x5E0,0x658},{0x664,0x668}})
        for(auto at=range.first;at<range.second;at+=4){std::uint32_t x=0;v.le32(at,x);std::memcpy(static_cast<std::uint8_t*>(dest)+at,&x,4);}
    // I quattro handle/puntatori vengono creati dal loader, non dal file.
    std::memset(static_cast<std::uint8_t*>(dest)+0x658,0,12);std::memset(static_cast<std::uint8_t*>(dest)+0x668,0,4);return true;
}

// Event DAT/BIN outer effect group has one nested 3/2-section record per entry.
// Parse all records before publishing; do not attach them to global shared effects.
inline bool event_effect_plan(const void* data,std::size_t size,bool bin,std::size_t expected,
                              std::vector<EffectRecordPlan>& dat,std::vector<EffectBinRecordPlan>& bindings){
    View v(data,size);std::uint32_t count=0;
    if(size>64*1024*1024||!v.fits(0,16)||!v.le32(4,count)||count>4096||
       (bin&&count!=expected))return false;
    std::vector<EffectRecordPlan> d;std::vector<EffectBinRecordPlan> b;
    std::size_t at=16,next=0;MapSpan payload{};
    for(std::uint32_t i=0;i<count;++i){
        if(!effect_outer(data,size,at,i+1==count,payload,next))return false;
        // Nested NEXT_ENTRY base is the nested section, not the event root.
        if(bin){
            std::vector<EffectBinRecordPlan> p;
            if(!effect_bin_plan(payload.data,payload.size,1,p))return false;
            b.push_back(std::move(p.front()));
        }else{
            EffectDatPlan p;
            if(!effect_dat_plan(payload.data,payload.size,false,1,p))return false;
            d.push_back(std::move(p.records.front()));
        }
        at=next;
    }
    dat=std::move(d);bindings=std::move(b);return true;
}
} // namespace jet2::xbox360::disc
