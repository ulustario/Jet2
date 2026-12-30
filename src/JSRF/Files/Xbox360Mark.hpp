#pragma once
#include "Xbox360Map.hpp"
namespace jet2::xbox360::disc {
enum class MarkPayload {Keys,Model,Motion,Texture,Camera};
struct MarkPlan {std::vector<MapSpan> records;};
inline bool mark_plan(const void* data,std::size_t size,MarkPayload kind,std::size_t cap,MarkPlan& out){
    SectionCursor s;if(!s.open(data,size)||s.remaining()>cap)return false;
    MarkPlan p;SectionEntry rec{};
    while(s.next(rec)){
        if(rec.payload){
            switch(kind){
            case MarkPayload::Keys:{std::uint32_t count=0;if(rec.size%4||!View(rec.payload,rec.size).le32(0,count)||count>rec.size/4-1)return false;break;}
            case MarkPayload::Model:if(rec.size<0x90)return false;break;
            case MarkPayload::Motion:if(rec.size<8)return false;break;
            case MarkPayload::Texture:{PlayerTexturePlan t{};if(!player_texture_plan(rec.payload,rec.size,t))return false;break;}
            case MarkPayload::Camera:if(rec.size<(p.records.empty()?0x48:0x14))return false;break;
            }
        }
        p.records.push_back({rec.payload,rec.size});
    }
    out=std::move(p);return true;
}
inline bool mark_flat(unsigned group,std::size_t i){
    switch(group){
    case 0:return i!=0&&i!=2&&i!=3&&i!=4&&i!=5&&i!=6&&(i<25||i>52);
    case 1:return i<94&&i!=48;
    case 2:return i==9||i==10||i==11;
    case 3:return true;
    default:return false;
    }
}
// Il loader texture comprime gli slot non vuoti per ciascuna fascia.
inline unsigned mark_texture_bucket(std::size_t i){
    switch(i){case 26:return 0;case 13:return 1;case 37:return 2;case 1:return 3;}
    return i>=39&&i<=118?4:(i>=119&&i<=198?5:6);
}
inline bool mark_texture_counts(const MarkPlan& p){
    unsigned counts[7]{};
    for(std::size_t i=0;i<p.records.size();++i)if(p.records[i].data){
        auto b=mark_texture_bucket(i);if(++counts[b]>(b<4?1u:80u))return false;
    }
    return true;
}
inline bool mark_fixed_texture_size(std::size_t size){
    // 1024x1024 BC2/DXT3 (0x206 -> surfaceFormat 0xE): 16 byte / blocco 4x4.
    return size==1024u*1024u;
}
} // namespace jet2::xbox360::disc
