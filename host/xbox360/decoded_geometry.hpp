#pragma once
#include "native_vertex_bridge.hpp"
#include "../../ports/xbox360/gpu/xenos_decode_cache.hpp"
namespace jet2::xbox360::graphics {
struct DecodedVertices {std::uint16_t attributes=0;};
struct DecodedIndices {std::uint32_t low=0,high=0,topology=0;};
using VertexDecodeCache=DecodeCache<float,DecodedVertices>;
using IndexDecodeCache=DecodeCache<std::uint32_t,DecodedIndices>;
// Input già verificato da prepare_streams (inclusi capacità e readable).
inline bool decode_vertices(VertexDecodeCache& cache,const fvf::Declaration& declaration,
    const vertex_bridge::PreparedStreams& args,std::size_t first,std::size_t count,bool allow,
    std::vector<float>& output,DecodedVertices& meta) {
    DecodeKey key{};key.words[0]=args.mask;key.words[1]=static_cast<std::uint32_t>(count);
    for(unsigned i=0;i<16;++i) {
        const auto& slot=declaration.layout.slot[i];
        if(args.mask&(1u<<i))key.words[2+i]=std::uint32_t(slot.stream)|(std::uint32_t(slot.type)<<8)|(std::uint32_t(slot.offset)<<16);
        const auto& stream=args.streams[i];
        if(stream.bytes) {
            if(!stream.stride||first>SIZE_MAX/stream.stride)return false;
            const auto start=first*stream.stride;
            if(start>=stream.length)return false;
            key.words[18+i]=stream.stride;key.spans[i]={stream.bytes+start,stream.length-start};
        }
    }
    if(allow&&cache.find(key,output,meta))return output.size()==args.floats&&meta.attributes==args.mask;
    if(args.floats>SIZE_MAX/sizeof(float))return false;
    DecodeSnapshot snapshot;
    const bool captured=allow&&cache.capture(key,args.floats*sizeof(float),snapshot);
    fvf::StreamView stable[16]{};
    for(unsigned i=0;i<16;++i)if(args.streams[i].bytes)stable[i]=captured?
        fvf::StreamView{snapshot.stream(i),snapshot.sizes[i],args.streams[i].stride}:args.streams[i];
    output.resize(args.floats);fvf::FetchInfo info{};
    if(!fvf::expand_vertex_declaration(declaration,stable,captured?0:first,count,output.data(),output.size(),info))return false;
    meta.attributes=info.attributes;
    if(captured)cache.retain(key,std::move(snapshot),output,meta);
    return meta.attributes==args.mask;
}
// Input WORD native già verificato da caller. Expand è la funzione
// originale Jet2, non una seconda implementazione della topologia.
template<class Expand>
bool decode_indices(IndexDecodeCache& cache,const std::uint16_t* indices,std::uint32_t count,
    std::uint32_t type,bool allow,std::vector<std::uint32_t>& output,DecodedIndices& meta,Expand expand) {
    if(!indices||!count||count>SIZE_MAX/sizeof(std::uint16_t)||count>SIZE_MAX/(3*sizeof(std::uint32_t)))return false;
    // Un singolo draw non può espandere oltre 32 MiB (limite conservativo).
    const std::size_t maxOutput=std::size_t(count)*3*sizeof(std::uint32_t);
    if(maxOutput>32u*1024u*1024u)return false;
    DecodeKey key{};key.words[0]=type;key.words[1]=count;
    key.spans[0]={reinterpret_cast<const std::uint8_t*>(indices),std::size_t(count)*sizeof(std::uint16_t)};
    if(allow&&cache.find(key,output,meta))return true;
    DecodeSnapshot snapshot;
    const bool captured=allow&&cache.capture(key,maxOutput,snapshot);
    const auto* src=captured?snapshot.stream(0):key.spans[0].bytes;
    auto read=[&](unsigned i){std::uint16_t value;std::memcpy(&value,src+std::size_t(i)*sizeof(value),sizeof(value));return std::uint32_t(value);};
    meta.low=UINT32_MAX;meta.high=0;
    for(unsigned i=0;i<count;++i) {
        const auto v=read(i);if(v<meta.low)meta.low=v;if(v>meta.high)meta.high=v;
    }
    meta.topology=static_cast<std::uint32_t>(expand(type,count,output,[&](unsigned i){return read(i)-meta.low;}));
    if(captured)cache.retain(key,std::move(snapshot),output,meta);
    return true;
}
}
