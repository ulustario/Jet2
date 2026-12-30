// Fallback indicizzato->non indicizzato: nessuna modifica a topologia,
// materiali, depth o ordine dei vertici. Vietato con shader VertexIndex.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace jet2::xbox360::graphics {
struct ExpansionPlan {std::size_t bytes=0;std::uint32_t vertices=0;};
constexpr bool plan_expansion(std::size_t source_bytes,std::uint32_t vertex_count,std::uint32_t stride,
        const std::uint32_t* indices,std::size_t index_span,std::size_t first,std::uint32_t count,
        std::int32_t base_vertex,bool reads_vertex_index,std::size_t max_bytes,ExpansionPlan& out) {
    out={};
    if(reads_vertex_index||!indices||!vertex_count||!count||!stride||stride%16||stride>16*16||
       vertex_count>source_bytes/stride||first>index_span||count>index_span-first||
       count>max_bytes/stride)return false;
    for(std::size_t i=0;i<count;++i) {
        const auto vertex=std::int64_t(indices[first+i])+base_vertex;
        if(vertex<0||std::uint64_t(vertex)>=vertex_count)return false;
    }
    out.bytes=std::size_t(count)*stride;out.vertices=count;return true;
}
inline bool overlaps(const void* a,std::size_t n,const void* b,std::size_t m) {
    const auto x=reinterpret_cast<std::uintptr_t>(a),y=reinterpret_cast<std::uintptr_t>(b);
    if(n>UINTPTR_MAX-x||m>UINTPTR_MAX-y)return true;
    return x<y+m&&y<x+n;
}
inline bool expand_indexed_vertices(const void* source,std::size_t source_bytes,std::uint32_t vertex_count,std::uint32_t stride,
        const std::uint32_t* indices,std::size_t index_span,std::size_t first,std::uint32_t count,
        std::int32_t base_vertex,bool reads_vertex_index,void* output,std::size_t output_capacity,ExpansionPlan& out) {
    out={};
    ExpansionPlan plan{};
    if(!source||!output||index_span>SIZE_MAX/sizeof(std::uint32_t)||
       !plan_expansion(source_bytes,vertex_count,stride,indices,index_span,first,count,base_vertex,reads_vertex_index,output_capacity,plan)||
       overlaps(source,source_bytes,output,plan.bytes)||overlaps(indices,index_span*sizeof(std::uint32_t),output,plan.bytes))return false;
    auto* dest=static_cast<std::uint8_t*>(output);
    auto* src=static_cast<const std::uint8_t*>(source);
    for(std::size_t i=0;i<count;++i){
        const auto vertex=std::size_t(std::int64_t(indices[first+i])+base_vertex);
        std::memcpy(dest+i*stride,src+vertex*stride,stride);
    }
    out=plan;return true;
}
}
