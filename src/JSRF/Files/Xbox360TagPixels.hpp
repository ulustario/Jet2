#pragma once
#include "Xbox360Disc.hpp"
namespace jet2::xbox360::disc {
// GRF picture payload: 18 byte prefix, then bottom-to-top BGRA bytes.
// Width/height are the original g_filePictureSizes entries; no guessed header fields.
inline bool tag_picture_copy(const void* src,std::size_t srcBytes,void* dst,std::size_t dstBytes,
                             int width,int height,int x,int y){
    constexpr int side=1024;
    if(!dst||width<=0||height<=0||x<0||y<0||width>side||height>side||x>side-width||y>side-height||
       dstBytes<std::size_t(side)*side*4)return false;
    const auto rowBytes=std::size_t(width)*4;
    if(!View(src,srcBytes).array(18,height,rowBytes))return false;
    auto input=static_cast<const std::uint8_t*>(src)+18;
    auto output=static_cast<std::uint8_t*>(dst);
    for(int row=0;row<height;++row)
        std::memcpy(output+(std::size_t(y+row)*side+x)*4,input+std::size_t(height-1-row)*rowBytes,rowBytes);
    return true;
}
// Il combined cache JTX è 1024x1024 BC3 = 0x100000 byte. Il codice
// originale attraversa la superficie come righe di 1024 DWORD compressi:
// per una regione 128x128 sono 128 DWORD * 32 righe (16 KiB BC3).
constexpr std::size_t tag_atlas_bytes=0x100000;
struct TagAtlasRect {unsigned x,y,w,h;};
inline bool tag_atlas_rect(unsigned kind,unsigned gang,TagAtlasRect& out){
    constexpr unsigned tile[5][4]={{7,0,1,1},{7,1,1,1},{4,0,3,2},{0,0,4,2},{0,0,8,2}};
    if(kind>=5||gang>=4)return false;
    TagAtlasRect r{tile[kind][0]*128,(tile[kind][1]+gang*2)*32,tile[kind][2]*128,tile[kind][3]*32};
    if(r.x+r.w>1024||r.y+r.h>256)return false;
    out=r;return true;
}
inline bool tag_atlas_copy(unsigned kind,unsigned gang,const void* src,std::size_t srcBytes,void* dst,std::size_t dstBytes){
    TagAtlasRect r{};
    if(!dst||dstBytes<tag_atlas_bytes||!tag_atlas_rect(kind,gang,r)||srcBytes!=std::size_t(r.w)*r.h*4||
       !View(src,srcBytes).fits(0,srcBytes))return false;
    auto input=static_cast<const std::uint8_t*>(src);
    auto output=static_cast<std::uint8_t*>(dst);
    for(unsigned row=0;row<r.h;++row)
        std::memcpy(output+(std::size_t(r.y+row)*1024+r.x)*4,input+std::size_t(row)*r.w*4,std::size_t(r.w)*4);
    return true;
}
// Custom save: header + seven 20-byte signatures + original layout blocks.
// Validate kind before using it as an index, and return the compressed pixel span.
struct CustomTagLayout {std::size_t total, pixelAt, pixelBytes;};
inline bool custom_tag_layout(unsigned kind,std::size_t bytes,CustomTagLayout& out){
    constexpr unsigned layout[5][4]={{0x800,0x10000,0x8000,0x4000},{0x800,0x10000,0x8000,0x4000},
       {0xC00,0x80000,0x40000,0x20000},{0x1000,0x80000,0x40000,0x20000},{0x2000,0x100000,0x80000,0x40000}};
    if(kind>=5)return false;
    const auto& l=layout[kind];CustomTagLayout r{0x37Cu+l[0]+l[1]+l[2]+l[3],16u+7u*20u+l[0]+l[1]+l[2],l[3]};
    if(bytes!=r.total||r.pixelAt>bytes||r.pixelBytes>bytes-r.pixelAt)return false;
    out=r;return true;
}
} // namespace jet2::xbox360::disc
// Il loader conserva la dimensione logica del solo file GRF residente.
extern "C" std::size_t WideMarkTexBytes(const void* bytes);
