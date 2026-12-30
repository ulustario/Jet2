#pragma once
#include "Xbox360Disc.hpp"
#include <vector>
#include <algorithm>
#include <set>

namespace jet2::xbox360::disc {
// Il DWORD missionCode del LoadedDemo è già native, non un array LE.
// Byte 1 del formato su disco = capitolo, indipendente dall'endianness CPU.
constexpr std::uint32_t demo_mission_chapter(std::uint32_t missionCode) {
    return (missionCode >> 8) & 0xFFu;
}
// DemoFileDisc, DemoEntryDisc, PlayerRecordDisc, DemoCamDisc di WideDemo.hpp.
// InputRecord di CPlayer.hpp: quattro WORD LE, bit15 frames = ultimo run.
struct DemoSpan { std::size_t offset=0,size=0; };
struct DemoEntryPlan { std::uint32_t frames=0;std::uint32_t players[4]{};std::uint32_t cameras=0,cameraCount=0; };
struct DemoCameraPlan { std::size_t offset=0;std::uint32_t keys=0; };
struct DemoPlan {
    std::uint32_t mission=0;
    std::int32_t chars[4]{};
    std::vector<DemoEntryPlan> entries;
    std::vector<DemoSpan> players;
    std::vector<DemoSpan> cameraArrays;
    std::vector<DemoSpan> keys;
};
namespace demo_detail {
struct Range{std::size_t offset,end;unsigned type;};
inline bool add(std::vector<Range>& ranges,std::size_t off,std::size_t n,unsigned type) {
    if(!n)return false;
    ranges.push_back({off,off+n,type});return true;
}
inline bool overlaps_ok(std::vector<Range>& ranges){
    std::sort(ranges.begin(),ranges.end(),[](auto a,auto b){return a.offset<b.offset;});
    std::size_t out=0;
    for(auto r:ranges){
        if(out&&r.offset<ranges[out-1].end){
            auto p=ranges[out-1];
            if(p.offset!=r.offset||p.end!=r.end||p.type!=r.type)return false;
        }else ranges[out++]=r;
    }
    return true;
}
}
// Determina limiti tramite tutti gli offset strutturati prima dei run input e
// delle camera key. Le subregioni CameraDisc sono poi validate dal decoder.
inline bool demo_plan(const void* data,std::size_t size,DemoPlan& out) {
    View v(data,size);
    std::uint32_t count=0;DemoPlan p;
    if(!v.le32(0,count)||!count||count>4096||size>64*1024*1024||
        !v.array(24,count,28)||!v.le32(4,p.mission))return false;
    auto headerEnd=24+std::size_t(count)*28;
    for(std::size_t i=0;i<4;++i)
        if(!v.integer(8+4*i,Order::Little,p.chars[i])||p.chars[i]<0||p.chars[i]>24)return false;
    std::set<std::size_t> boundaries{0,headerEnd,size};
    std::vector<demo_detail::Range> ranges{{0,headerEnd,0}};
    std::set<std::uint32_t> playerStarts,cameraStarts,keyStarts;
    std::uint64_t totalCameras=0;
    for(std::size_t i=0;i<count;++i){
        auto at=24+28*i;DemoEntryPlan e{};
        if(!v.le32(at,e.frames)||!e.frames||!v.le32(at+20,e.cameras)||!v.le32(at+24,e.cameraCount)||
            !e.cameraCount||e.cameras<headerEnd||e.cameras%4||!v.array(e.cameras,e.cameraCount,48))return false;
        totalCameras+=e.cameraCount;if(totalCameras>65536)return false;
        boundaries.insert(e.cameras);
        if(cameraStarts.insert(e.cameras).second){
            p.cameraArrays.push_back({e.cameras,std::size_t(e.cameraCount)*48});
            demo_detail::add(ranges,e.cameras,std::size_t(e.cameraCount)*48,2);
        }else {
            bool found=false;for(auto a:p.cameraArrays)if(a.offset==e.cameras&&a.size==std::size_t(e.cameraCount)*48)found=true;
            if(!found)return false;
        }
        for(std::size_t j=0;j<4;++j){
            if(!v.le32(at+4+4*j,e.players[j]))return false;
            auto off=e.players[j];
            if(off){
                if(off<headerEnd||off%4||!v.fits(off,52))return false;
                playerStarts.insert(off);boundaries.insert(off);
            }
        }
        for(std::size_t j=0;j<e.cameraCount;++j){
            auto ca=std::size_t(e.cameras)+48*j;
            std::uint32_t frames=0,keys=0;
            if(!v.le32(ca,frames)||!frames||!v.le32(ca+12,keys))return false;
            if(keys){
                if(keys<headerEnd||keys%4||!v.fits(keys,12))return false;
                keyStarts.insert(keys);boundaries.insert(keys);
            }
        }
        p.entries.push_back(e);
    }
    for(auto off:playerStarts){
        auto end=*boundaries.upper_bound(off);
        if(end-off<52)return false;
        std::uint32_t state=0,input=0,path=0;
        if(!v.le32(off,state)||!v.le32(off+44,input)||!v.le32(off+48,path)||
            (state!=0&&state!=1)||input!=52||path)return false;
        std::size_t bytes=52;
        if(state==1){
            bool last=false;
            while(end-off-bytes>=8){
                std::uint16_t frames=0;if(!v.le16(std::size_t(off)+bytes,frames)||!(frames&0x7FFF))return false;
                bytes+=8;
                if(frames&0x8000){last=true;break;}
            }
            if(!last)return false;
        }
        p.players.push_back({off,bytes});demo_detail::add(ranges,off,bytes,1);
    }
    for(auto off:keyStarts){
        auto end=*boundaries.upper_bound(off);
        CameraHeader h{};
        auto raw=static_cast<const std::uint8_t*>(data);
        if(!camera_header(View(raw+off,end-off),h))return false;
        p.keys.push_back({off,end-off});demo_detail::add(ranges,off,end-off,3);
    }
    if(!demo_detail::overlaps_ok(ranges))return false;
    out=std::move(p);return true;
}
inline const DemoSpan* demo_span(const std::vector<DemoSpan>& spans,std::size_t offset){
    for(auto& s:spans)if(s.offset==offset)return &s;
    return nullptr;
}
inline bool demo_input_to_native(const void* data,std::size_t size,void* out) {
    if(!out||!size||size%8)return false;
    View v(data,size);auto dest=static_cast<std::uint8_t*>(out);
    for(std::size_t i=0;i<size;i+=2){
        std::uint16_t x=0;if(!v.le16(i,x))return false;
        std::memcpy(dest+i,&x,2);
    }
    return true;
}
} // namespace jet2::xbox360::disc
