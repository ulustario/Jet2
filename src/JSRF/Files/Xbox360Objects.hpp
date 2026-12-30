#pragma once
#include "Xbox360Map.hpp"
namespace jet2::xbox360::disc {
inline bool object_dat_plan(const void* data,std::size_t size,bool car,MapPlan& out){
    constexpr MapKind kinds[]={MapKind::Texture,MapKind::Texture,MapKind::Model,MapKind::Model};
    return map_plan_typed(data,size,kinds,car?4:3,out);
}
inline bool object_bin_plan(const void* data,std::size_t size,bool car,MapPlan& out){
    constexpr MapKind stage[]={MapKind::PartKeys,MapKind::Motion,MapKind::Opaque,MapKind::Opaque,MapKind::Opaque,MapKind::Opaque};
    constexpr MapKind cars[]={MapKind::Opaque,MapKind::PartKeys,MapKind::PartKeys,MapKind::Opaque,MapKind::Opaque,MapKind::Opaque,MapKind::Opaque};
    return car?map_plan_typed(data,size,cars,7,out):map_plan_typed(data,size,stage,6,out);
}
// Solo tabelle tipizzate dai consumer FileGet(kind5), ogni record interamente DWORD
// salvo FallingObjectRecord: ultimo 0x10 byte sono padding.
inline std::size_t stage_record_stride(std::size_t kind){
    constexpr std::size_t strides[]={0x40,0x30,0x30,0,0x38,0x78,0xF0,0x40,0x20,0xB8,0,0x40,0x40,0x38,0x30,0x34,0x4C,0x68};
    return kind<sizeof(strides)/sizeof(strides[0])?strides[kind]:0;
}
inline std::size_t car_record_stride(std::size_t kind){
    constexpr std::size_t strides[]={0x68,0x18,0x20};
    return kind<3?strides[kind]:0;
}
inline std::uint8_t* copy_object_records(const void* data,std::size_t size,std::size_t stride,std::size_t wordsBytes){
    View v(data,size);
    if(!stride||!wordsBytes||wordsBytes>stride||wordsBytes%4||size%stride||!size||size>64*1024*1024||!v.fits(0,size))return nullptr;
    auto out=static_cast<std::uint8_t*>(::operator new(size));if(!out)return nullptr;
    std::memcpy(out,data,size);
    for(std::size_t i=0;i<size;i+=stride)for(std::size_t j=0;j<wordsBytes;j+=4){
        std::uint32_t x=0;v.le32(i+j,x);std::memcpy(out+i+j,&x,4);
    }
    return out;
}
inline bool object_rail_slot(std::uint32_t file,std::size_t i){
    return (file==2&&i<=4)||(file==3&&i>=7&&i<=0x12);
}
inline bool object_rail_plan(const void* data,std::size_t size,std::uint32_t& off,std::uint32_t& count){
    View v(data,size);std::uint32_t o=0,c=0;
    if(!v.fits(0,12)||!v.le32(0,o)||!v.le32(4,c)||(!o!=!c)||o%4||(o&&o<12)||!v.array(o,c,24))return false;
    off=o;count=c;return true;
}
inline bool car_track_valid(const void* data,std::size_t size){
    View v(data,size);std::uint32_t count=0,length=0;
    if(!v.le32(0,count)||!v.le32(4,length)||count<2||!v.array(8,count,16))return false;
    std::uint32_t prev=0;
    for(std::size_t i=0;i<count;++i){std::uint32_t d=0;v.le32(8+i*16,d);if(i&&d<=prev)return false;prev=d;}
    return prev==length;
}
// TagData (0xB8), offsets relativi al tag CarObj (non Mission.bin).
struct ObjectTagPlan {
    std::uint32_t marks=0,count=0,points=0,volume=0,matrix=0;
};
inline bool object_tag_plan(const void* data,std::size_t size,ObjectTagPlan& out){
    View v(data,size);ObjectTagPlan p{};
    if(!v.fits(0,0xB8)||!v.le32(0x9C,p.marks)||!v.le32(0xA0,p.count)||!v.le32(0xAC,p.points)||!v.le32(0xB0,p.volume)||!v.le32(0xB4,p.matrix))return false;
    if(p.count>10||(!p.count!=!p.marks))return false;
    std::vector<std::pair<std::size_t,std::size_t>> ranges={{0,0xB8}};
    auto add=[&](std::uint32_t at,std::size_t len){
        if(!at)return true;
        if(at%4||!v.fits(at,len))return false;
        for(auto r:ranges)if(at<r.first+r.second&&r.first<at+len)return false;
        ranges.push_back({at,len});return true;
    };
    if(!add(p.marks,p.count*0xA8)||!add(p.points,0x50)||!add(p.volume,0x90)||!add(p.matrix,0x40))return false;
    out=p;return true;
}
} // namespace jet2::xbox360::disc
