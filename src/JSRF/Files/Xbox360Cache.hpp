#pragma once
#include "Xbox360Disc.hpp"
#include <vector>
#include <cstring>

namespace jet2::xbox360::disc {
// Cache00..08.tbl / DmCache: count, offset array of offset stringhe.
// Il cache builder ha 256 bit per tabella e buffer path[260].
struct CachePathPlan{std::uint32_t array=0;std::vector<std::uint32_t> paths;};
inline bool cache_path_plan(const void* data,std::size_t size,CachePathPlan& out) {
    View v(data,size);
    std::uint32_t count=0,offset=0;
    if(!v.le32(0,count)||!v.le32(4,offset)||count>256||
        (count&&(offset<8||offset%4||!v.array(offset,count,4))))return false;
    CachePathPlan p;p.array=offset;p.paths.reserve(count);
    auto raw=static_cast<const std::uint8_t*>(data);
    for(std::size_t i=0;i<count;++i){
        std::uint32_t path=0;
        if(!v.le32(std::size_t(offset)+4*i,path)||path<8||!v.fits(path,1))return false;
        // I percorsi di gioco sono assoluti del disco Xbox, non host paths.
        auto str=reinterpret_cast<const char*>(raw+path);
        std::size_t max=size-path;if(max>260)max=260;
        auto terminator=static_cast<const char*>(std::memchr(str,0,max));
        if(!terminator)return false;
        auto len=std::size_t(terminator-str);
        if(len<9||((str[0]!='D'&&str[0]!='A'&&str[0]!='d'&&str[0]!='a')||str[1]!=':'||str[2]!='\\'))return false;
        constexpr char prefix[]="media\\";
        for(unsigned j=0;j<6;++j) {
            char ch=str[3+j];if(ch>='A'&&ch<='Z')ch=static_cast<char>(ch+'a'-'A');
            if(ch!=prefix[j])return false;
        }
        auto end=std::size_t(path)+len+1;
        if(path<std::size_t(offset)+count*4 && end>offset)return false;
        for(std::size_t j=3;j+1<len;++j){
            if(str[j]=='.'&&str[j+1]=='.'&&(j==3||str[j-1]=='\\')&&
                (j+2==len||str[j+2]=='\\'))return false;
            if(str[j]=='/'||str[j]==':')return false;
        }
        p.paths.push_back(path);
    }
    out=std::move(p);return true;
}
inline bool cache_done(const std::uint32_t* row,std::size_t count) {
    if(!row||count>256)return false;
    for(std::size_t i=0;i<count;++i)if(!(row[i/32]&(std::uint32_t(1)<<(i%32))))return false;
    return true;
}
} // namespace jet2::xbox360::disc
