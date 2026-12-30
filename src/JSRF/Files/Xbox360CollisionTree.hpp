#pragma once
#include "Xbox360Disc.hpp"
#include <vector>
#include <map>
#include <iterator>
#include <utility>
namespace jet2::xbox360::disc {
// CollisionTreeNode 0x30, CollisionTreeSource 0x10, D3DVECTOR e
// ObjectModelTriangle 0x0C. Tutti i campi sono DWORD, inclusi indici packed.
struct CollisionTreePlan {
    enum class Kind{Node,Source,Vertices,Triangles};
    struct Span{std::size_t offset,size;Kind kind;};
    std::map<std::size_t,Span> spans;
    std::vector<std::size_t> pointers;
};
inline bool collision_tree_plan(const void* data,std::size_t size,CollisionTreePlan& out){
    using K=CollisionTreePlan::Kind;
    View v(data,size);if(!v.fits(0,0x30)||size>64*1024*1024)return false;
    CollisionTreePlan p{};
    auto span=[&](std::uint32_t off,std::size_t len,K kind,bool repeat){
        if(!len||off%4||!v.fits(off,len))return false;
        auto found=p.spans.lower_bound(off);
        if(found!=p.spans.end()&&found->first==off)return repeat&&found->second.size==len&&found->second.kind==kind;
        if(found!=p.spans.end()&&off+len>found->first)return false;
        if(found!=p.spans.begin()){auto prev=std::prev(found);if(prev->first+prev->second.size>off)return false;}
        p.spans.emplace(off,CollisionTreePlan::Span{off,len,kind});return true;
    };
    auto pointer=[&](std::size_t at,std::uint32_t& off){
        if(!v.le32(at,off))return false;
        if(off)p.pointers.push_back(at);
        return true;
    };
    std::vector<std::uint32_t> todo{0};
    while(!todo.empty()){
        auto off=todo.back();todo.pop_back();
        // Ogni nodo ha un solo padre; un duplicato sarebbe un ciclo o doppia free.
        if(!span(off,0x30,K::Node,false)||p.spans.size()>65536)return false;
        std::uint32_t source=0,child=0,next=0;
        if(!pointer(off+0x24,source)||!pointer(off+0x28,child)||!pointer(off+0x2C,next))return false;
        if(child)todo.push_back(child);
        if(next)todo.push_back(next);
        if(source){
            auto found=p.spans.find(source);
            if(found!=p.spans.end()&&found->second.kind==K::Source)continue;
            if(!span(source,0x10,K::Source,false))return false;
            std::uint32_t vo=0,vc=0,to=0,tc=0;
            if(!pointer(source,vo)||!v.le32(source+4,vc)||!pointer(source+8,to)||!v.le32(source+12,tc))return false;
            if(vc>65536||tc>size/12||vc>size/12)return false;
            if((!vc)!=(!vo)||(!tc)!=(!to))return false;
            if(vc&&!span(vo,std::size_t(vc)*12,K::Vertices,true))return false;
            if(tc&&!span(to,std::size_t(tc)*12,K::Triangles,true))return false;
            for(std::size_t i=0;i<tc;++i){
                std::uint32_t ab=0,c=0;v.le32(to+i*12,ab);v.le32(to+i*12+4,c);
                if((ab>>16)>=vc||(ab&0xFFFF)>=vc||(c>>16)>=vc)return false;
            }
        }
    }
    out=std::move(p);return true;
}
inline bool normalize_collision_tree(const void* data,std::size_t size,const CollisionTreePlan& plan,void* dest){
    View v(data,size);if(!dest||!v.fits(0,size))return false;
    std::memcpy(dest,data,size);
    for(const auto& item:plan.spans){
        auto span=item.second;
        if(!v.fits(span.offset,span.size)||span.size%4)return false;
        for(std::size_t j=0;j<span.size;j+=4){
            std::uint32_t x=0;v.le32(span.offset+j,x);
            std::memcpy(static_cast<std::uint8_t*>(dest)+span.offset+j,&x,4);
        }
    }
    return true;
}
} // namespace jet2::xbox360::disc
