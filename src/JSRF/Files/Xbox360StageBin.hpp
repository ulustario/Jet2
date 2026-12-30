#pragma once
#include "Xbox360Disc.hpp"
#include <vector>
#include <algorithm>
#include <set>
#include <new>

namespace jet2::xbox360::disc {
// StageHeaderDisc + CollisionsDisc, RailsDisc, VisualsDisc: gli offset
// interni hanno basi distinte. La copia mantiene layout/offset nativi, senza
// relocation, così StageBuilt crea gli stessi oggetti e riferimenti.
namespace stage_detail {
enum class Type { Header, CollisionHead, CollisionGroups, CollisionModels, Vertex, Triangle,
    RailHead,RailLists, RailItems, Path, RailNodes, VisualHead, ObjectGroups, Objects,
    Regions, Subregions, Visible, Direction, Colour, Light };
struct Range { std::size_t begin,end,stride,prefix;Type type; };
struct Plan {
    std::vector<Range> ranges;
    std::vector<std::size_t> emptyOffsets;
    void empty(std::size_t at,std::uint32_t count) { if(!count) emptyOffsets.push_back(at); }
    bool add(View v,std::size_t base,std::uint32_t at,std::uint32_t count,
             std::size_t stride,std::size_t prefix,Type type,bool allowZero=false) {
        if (!count) return true;
        if ((!allowZero && !at) || at%4 || !v.array(at,count,stride)) return false;
        auto start=base+at;
        ranges.push_back({start,start+std::size_t(count)*stride,stride,prefix,type});
        return true;
    }
    bool finish() {
        std::sort(ranges.begin(),ranges.end(),[](auto a,auto b){return a.begin<b.begin;});
        std::size_t n=0;
        for(auto r:ranges) {
            if(n && r.begin<ranges[n-1].end) {
                auto p=ranges[n-1];
                // I path sono condivisi da più celle: stessa regione identica, una conversione.
                if(r.begin!=p.begin || r.end!=p.end || r.type!=p.type || r.stride!=p.stride || r.prefix!=p.prefix) return false;
            } else ranges[n++]=r;
        }
        ranges.resize(n);return true;
    }
};
inline bool pair(View v,std::size_t at,std::uint32_t& off,std::uint32_t& count) {
    return v.le32(at,off) && v.le32(at+4,count);
}
inline bool collisions(View v,std::size_t base,Plan &plan) {
    std::uint32_t sets=0,count=0;
    if (!plan.add(v,base,0,1,0x20,8,Type::CollisionHead,true) || !pair(v,0,sets,count) ||
        count>65536 || !plan.add(v,base,sets,count,0x20,0x20,Type::CollisionGroups)) return false;
    plan.empty(base,count);
    std::uint64_t totalModels=0;
    for(std::size_t i=0;i<count;++i) {
        std::uint32_t models=0,mc=0;
        if (!pair(v,std::size_t(sets)+i*0x20+0x18,models,mc) ||
            !plan.add(v,base,models,mc,0x70,0x70,Type::CollisionModels)) return false;
        plan.empty(base+std::size_t(sets)+i*0x20+0x18,mc);
        totalModels+=mc;if(totalModels>262144) return false;
        for(std::size_t j=0;j<mc;++j) {
            auto at=std::size_t(models)+j*0x70;
            std::uint32_t verts=0,vc=0,tri=0,tc=0;
            if (!pair(v,at+0x58,verts,vc) || !pair(v,at+0x60,tri,tc) ||
                // QueryStage avanza di 0x10 per vertice, anche se usa solo XYZ.
                !plan.add(v,base,verts,vc,16,16,Type::Vertex) ||
                !plan.add(v,base,tri,tc,8,8,Type::Triangle)) return false;
            plan.empty(base+at+0x58,vc);plan.empty(base+at+0x60,tc);
            for(std::size_t k=0;k<tc;++k) {
                std::uint32_t idx=0,flags=0;
                auto record=std::size_t(tri)+k*8;
                if(!v.le32(record,idx)||!v.le32(record+4,flags))return false;
                for(unsigned q=0;q<3;++q)if(((idx>>(q*10))&0x3FF)>=vc)return false;
                // QueryStage usa 6 selettori a 2 bit per scegliere i tre
                // vertici dell'AABB. Il valore 3 leggerebbe index[3] fuori limite.
                for(unsigned q=0;q<6;++q)if(((flags>>(16+q*2))&3)==3)return false;
            }
        }
    }
    return true;
}
inline bool rails(View v,std::size_t base,std::uint32_t limit,Plan &plan) {
    std::uint32_t lists=0;
    if (!plan.add(v,base,0,1,4,4,Type::RailHead,true) || !v.le32(0,lists) || !limit ||
        !plan.add(v,base,lists,0x400,8,8,Type::RailLists)) return false;
    std::set<std::uint32_t> seen;
    std::uint64_t slots=0;
    for(std::size_t i=0;i<0x400;++i) {
        std::uint32_t items=0,count=0;
        if (!pair(v,std::size_t(lists)+8*i,items,count) ||
            !plan.add(v,base,items,count,4,4,Type::RailItems))return false;
        plan.empty(base+std::size_t(lists)+8*i,count);
        slots+=count;if(slots>1048576)return false;
        for(std::size_t j=0;j<count;++j) {
            std::uint32_t path=0;
            if(!v.le32(std::size_t(items)+4*j,path))return false;
            if(!seen.insert(path).second)continue;
            std::uint32_t nodes=0,nc=0;
            if (!plan.add(v,base,path,1,0x24,0x24,Type::Path) || !pair(v,path,nodes,nc) ||
                (nc && nodes>=limit) || !plan.add(v,base,nodes,nc,0x18,0x18,Type::RailNodes))return false;
            plan.empty(base+path,nc);
        }
    }
    return true;
}
inline bool visuals(View v,std::size_t base,std::uint32_t models,Plan &plan) {
    std::uint32_t groups=0,regions=0,count=0;
    if (!plan.add(v,base,0,1,12,12,Type::VisualHead,true) ||
        !v.le32(0,groups)||!v.le32(4,regions)||!v.le32(8,count)||!count||count>256||
        !plan.add(v,base,groups,count,8,8,Type::ObjectGroups) ||
        !plan.add(v,base,regions,count,0x154,0x114,Type::Regions)) return false;
    std::uint64_t objects=0;
    constexpr std::size_t fields[]={0x90,0x98,0xF0,0xF8,0x100,0x108};
    constexpr std::size_t strides[]={0x90,4,0x30,0x40,0x40,0x80};
    constexpr std::size_t prefixes[]={0x90,4,0x2C,0x34,0x34,0x78}; // pad raw
    constexpr Type types[]={Type::Subregions,Type::Visible,Type::Direction,Type::Colour,Type::Colour,Type::Light};
    for(std::size_t i=0;i<count;++i) {
        std::uint32_t off=0,n=0;
        if (!pair(v,std::size_t(groups)+8*i,off,n) ||
            !plan.add(v,base,off,n,0x50,0x50,Type::Objects)) return false;
        plan.empty(base+std::size_t(groups)+8*i,n);
        objects+=n;if(objects>1048576)return false;
        for(std::size_t j=0;j<n;++j) {
            std::uint32_t model=0,type=0; auto at=std::size_t(off)+j*0x50;
            if(!v.le32(at+0x40,model)||!v.le32(at+0x44,type)||model>=models||type>3)return false;
        }
        for(std::size_t k=0;k<6;++k) {
            auto at=std::size_t(regions)+i*0x154+fields[k];
            if(!pair(v,at,off,n)||!plan.add(v,base,off,n,strides[k],prefixes[k],types[k]))return false;
            plan.empty(base+at,n);
            if(k==1)for(std::size_t j=0;j<n;++j) {
                std::uint32_t idx=0;if(!v.le32(std::size_t(off)+j*4,idx)||idx>=count)return false;
            }
        }
        auto at=std::size_t(regions)+i*0x154;
        std::uint32_t key100=0,key101=0,anim=0;
        if(!v.le32(at+0xE8,key100)||!v.le32(at+0xEC,key101)||!v.le32(at+0x110,anim)||
            anim>=10)return false;
    }
    return true;
}
}
inline std::uint8_t* copy_stage_bin(const void* data,std::size_t size) {
    using namespace stage_detail;
    View v(data,size);
    if(!v.fits(0,0xA0)||size>64*1024*1024)return nullptr;
    std::uint32_t c=0,r=0,visual=0,limit=0,models=0,sets=0,start0=0,start1=0;
    if(!v.le32(0,c)||!v.le32(8,r)||!v.le32(12,limit)||!v.le32(16,visual)||
        !v.le32(24,models)||!v.le32(28,start0)||!v.le32(32,start1)||!v.le32(36,sets)||
        models>262144||sets>65536||start0>start1||start1>sets)return nullptr;
    std::uint32_t roots[]={c,r,visual};
    for(auto at:roots)if(at<0xA0||at%4||at>=size)return nullptr;
    if(c==r||c==visual||r==visual)return nullptr;
    for(std::size_t i=0;i<33;++i){std::uint32_t x=0;if(!v.le32(28+i*4,x)||x>sets)return nullptr;}
    auto raw=static_cast<const std::uint8_t*>(data);
    auto view=[&](std::uint32_t at) {
        std::size_t end=size;
        for(auto x:roots)if(x>at&&x<end)end=x;
        return View(raw+at,end-at);
    };
    Plan p;
    if(!p.add(v,0,0,1,0xA0,0xA0,Type::Header,true) ||
       !collisions(view(c),c,p)||!rails(view(r),r,limit,p)||!visuals(view(visual),visual,models,p)||!p.finish())return nullptr;
    auto out=static_cast<std::uint8_t*>(::operator new(size));
    if(!out)return nullptr;
    std::memcpy(out,data,size);
    for(auto a:p.ranges)for(auto i=a.begin;i<a.end;i+=a.stride)for(std::size_t j=0;j<a.prefix;j+=4){
        std::uint32_t x=0;v.le32(i+j,x);std::memcpy(out+i+j,&x,4);
    }
    for(auto at:p.emptyOffsets)std::memset(out+at,0,4);
    return out;
}
} // namespace jet2::xbox360::disc
