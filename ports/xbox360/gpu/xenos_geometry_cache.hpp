#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include <utility>
namespace jet2::xbox360::graphics {
// Snapshot esatto dei buffer già decodificati dal frontend. Tag campionato
// solo come filtro, mai prova di identità; il confronto completo è obbligatorio.
struct GeometryIdentity {
    const void* vertices=nullptr;std::size_t vertex_bytes=0;
    const void* indices=nullptr;std::size_t index_bytes=0;
    unsigned stride=0;
    bool valid() const {
        return vertices&&indices&&stride&&vertex_bytes&&index_bytes&&vertex_bytes<=SIZE_MAX-index_bytes;
    }
    std::uint64_t tag() const {
        std::uint64_t hash=UINT64_C(0xcbf29ce484222325);
        auto mix=[&](std::uint64_t v){hash=(hash^v)*UINT64_C(0x100000001b3);};
        auto sample=[&](const void* input,std::size_t n) {
            const auto* p=static_cast<const std::uint8_t*>(input);
            // 16 positions spanning all bytes; size_t multiplication cannot overflow.
            for(unsigned i=0;i<16;++i)mix(p[(n-1)/15*i+((n-1)%15)*i/15]);
        };
        mix(stride);mix(vertex_bytes);mix(index_bytes);sample(vertices,vertex_bytes);sample(indices,index_bytes);
        return hash;
    }
};
template<class T,std::size_t Buckets=128,std::size_t Ways=8> class GeometryCache {
    struct Entry {
        T* value=nullptr;std::vector<std::uint8_t> v,i;
        std::uint64_t tag=0,tick=0,bytes=0;unsigned stride=0;
    };
    std::array<Entry,Buckets*Ways> entries{};
    std::uint64_t tick=0,budget,maximum;
    template<class Release> void drop(Entry& e,Release release) {
        if(!e.value)return;
        release(e.value);bytes-=e.bytes;++evictions;--count;e=Entry{};
    }
public:
    std::uint64_t hits=0,misses=0,evictions=0,bytes=0;
    std::uint32_t count=0;
    GeometryCache(std::uint64_t cap,std::uint64_t max_entry):budget(cap),maximum(max_entry){}
    T* find(const GeometryIdentity& k) {
        if(!k.valid()||k.vertex_bytes+k.index_bytes>maximum){++misses;return nullptr;}
        const auto tag=k.tag();const auto begin=(tag%Buckets)*Ways;
        for(std::size_t j=begin;j<begin+Ways;++j) {
            auto& e=entries[j];
            if(e.value&&e.tag==tag&&e.stride==k.stride&&e.v.size()==k.vertex_bytes&&e.i.size()==k.index_bytes&&
               !std::memcmp(e.v.data(),k.vertices,k.vertex_bytes)&&!std::memcmp(e.i.data(),k.indices,k.index_bytes)) {
                e.tick=++tick;++hits;return e.value;
            }
        }
        ++misses;return nullptr;
    }
    template<class Release> bool retain(const GeometryIdentity& k,T* value,std::uint64_t gpu_bytes,Release release) {
        if(!value||!k.valid()||gpu_bytes>maximum||k.vertex_bytes+k.index_bytes>maximum-gpu_bytes)return false;
        Entry next{};const auto* v=static_cast<const std::uint8_t*>(k.vertices);
        const auto* i=static_cast<const std::uint8_t*>(k.indices);
        next.v.assign(v,v+k.vertex_bytes);next.i.assign(i,i+k.index_bytes);
        // Conta la capacità effettiva dei vettori, non soltanto size().
        if(next.v.capacity()>maximum-gpu_bytes||
           next.i.capacity()>maximum-gpu_bytes-next.v.capacity())return false;
        next.bytes=gpu_bytes+next.v.capacity()+next.i.capacity();
        if(next.bytes>budget)return false;
        next.tag=k.tag();next.stride=k.stride;next.value=value;next.tick=++tick;
        const auto begin=(next.tag%Buckets)*Ways;
        auto* slot=&entries[begin];
        for(std::size_t j=begin;j<begin+Ways;++j) {
            auto& e=entries[j];if(!e.value){slot=&e;break;}
            if(e.tick<slot->tick)slot=&e;
        }
        drop(*slot,release);
        while(bytes>budget-next.bytes) {
            Entry* oldest=nullptr;
            for(auto& e:entries)if(e.value&&(!oldest||e.tick<oldest->tick))oldest=&e;
            if(!oldest)return false; // incoerenza: non supera il cap
            drop(*oldest,release);
        }
        bytes+=next.bytes;++count;*slot=std::move(next);return true;
    }
    template<class Release> void clear(Release release) {for(auto& e:entries)drop(e,release);}
};
}
