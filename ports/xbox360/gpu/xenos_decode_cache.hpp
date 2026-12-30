#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include <utility>
namespace jet2::xbox360::graphics {
struct DecodeSpan {const std::uint8_t* bytes=nullptr;std::size_t size=0;};
struct DecodeKey {
    // Attributi e stride: identità esplicita, senza padding di struct o puntatori.
    std::array<std::uint32_t,34> words{};
    std::array<DecodeSpan,16> spans{};
    std::size_t bytes() const {
        std::size_t total=0;
        for(auto span:spans) {
            if((span.size&&!span.bytes)||span.size>SIZE_MAX-total)return SIZE_MAX;
            total+=span.size;
        }
        return total;
    }
    std::uint64_t tag() const {
        std::uint64_t hash=UINT64_C(0xcbf29ce484222325);
        auto mix=[&](std::uint64_t a){hash=(hash^a)*UINT64_C(0x100000001b3);};
        for(auto word:words)mix(word);
        for(auto span:spans) {
            mix(span.size);if(!span.size)continue;
            for(unsigned j=0;j<8;++j)mix(span.bytes[(span.size-1)/7*j+((span.size-1)%7)*j/7]);
        }
        return hash;
    }
};
struct DecodeSnapshot {
    std::array<std::size_t,16> sizes{};
    std::vector<std::uint8_t> data;
    bool capture(const DecodeKey& key,std::size_t maximum) {
        const auto n=key.bytes();if(n==SIZE_MAX||!n||n>maximum)return false;
        data.resize(n);std::size_t offset=0;
        for(unsigned i=0;i<16;++i) {
            const auto span=key.spans[i];sizes[i]=span.size;
            if(span.size)std::memcpy(data.data()+offset,span.bytes,span.size);
            offset+=span.size;
        }
        return true;
    }
    const std::uint8_t* stream(unsigned i) const {
        if(i>=16||!sizes[i])return nullptr;
        std::size_t offset=0;for(unsigned j=0;j<i;++j)offset+=sizes[j];return data.data()+offset;
    }
    bool matches(const DecodeKey& key) const {
        for(unsigned i=0;i<16;++i) {
            if(sizes[i]!=key.spans[i].size)return false;
            if(sizes[i]&&std::memcmp(stream(i),key.spans[i].bytes,sizes[i]))return false;
        }
        return true;
    }
};
template<class T,class Meta,std::size_t Buckets=128,std::size_t Ways=4> class DecodeCache {
    struct Entry {
        DecodeSnapshot input;std::array<std::uint32_t,34> key{};std::vector<T> output;Meta meta{};
        std::uint64_t tag=0,tick=0,bytes=0;bool valid=false;
    };
    std::array<Entry,Buckets*Ways> entries{};
    std::uint64_t tick=0,budget,maximum;
    void drop(Entry& e) {if(e.valid){bytes-=e.bytes;--count;++evictions;e=Entry{};}}
public:
    std::uint64_t hits=0,misses=0,evictions=0,bytes=0;unsigned count=0;
    DecodeCache(std::uint64_t cap,std::uint64_t entry_cap):budget(cap),maximum(entry_cap){}
    bool eligible(const DecodeKey& key,std::size_t output_bytes) const {
        const auto n=key.bytes();
        return n&&n!=SIZE_MAX&&n<=maximum&&output_bytes<=maximum-n;
    }
    bool find(const DecodeKey& key,std::vector<T>& output,Meta& meta) {
        if(!eligible(key,0)){++misses;return false;}
        const auto tag=key.tag();const auto begin=(tag%Buckets)*Ways;
        for(std::size_t j=begin;j<begin+Ways;++j) {
            auto& e=entries[j];
            if(e.valid&&e.tag==tag&&e.key==key.words&&e.input.matches(key)) {
                output=e.output;meta=e.meta;e.tick=++tick;++hits;return true;
            }
        }
        ++misses;return false;
    }
    // Snapshot eseguito PRIMA della decodifica. Il caller decodifica
    // esclusivamente lo snapshot, dunque il risultato coincide col key
    // anche se la risorsa sorgente muta durante la conversione.
    bool capture(const DecodeKey& key,std::size_t output_bytes,DecodeSnapshot& snapshot) const {
        return eligible(key,output_bytes)&&snapshot.capture(key,maximum-output_bytes);
    }
    bool retain(const DecodeKey& key,DecodeSnapshot&& input,const std::vector<T>& output,const Meta& meta) {
        if(input.data.empty()||output.size()>SIZE_MAX/sizeof(T)||!eligible(key,output.size()*sizeof(T)))return false;
        if(input.data.capacity()>maximum)return false;
        Entry next{};next.input=std::move(input);next.key=key.words;next.output=output;next.meta=meta;
        if(next.output.capacity()>(maximum-next.input.data.capacity())/sizeof(T))return false;
        next.bytes=next.input.data.capacity()+next.output.capacity()*sizeof(T);
        if(next.bytes>budget)return false;
        // Tag ricalcolato sullo snapshot, non sulla memoria che potrebbe
        // essere già stata modificata dopo capture.
        DecodeKey stable=key;
        for(unsigned i=0;i<16;++i)stable.spans[i]={next.input.stream(i),next.input.sizes[i]};
        next.tag=stable.tag();next.tick=++tick;next.valid=true;
        const auto begin=(next.tag%Buckets)*Ways;
        auto* slot=&entries[begin];
        for(std::size_t j=begin;j<begin+Ways;++j) {
            auto& e=entries[j];if(!e.valid){slot=&e;break;}
            if(e.tick<slot->tick)slot=&e;
        }
        drop(*slot);
        while(bytes>budget-next.bytes) {
            Entry* oldest=nullptr;
            for(auto& e:entries)if(e.valid&&(!oldest||e.tick<oldest->tick))oldest=&e;
            if(!oldest)return false;
            drop(*oldest);
        }
        bytes+=next.bytes;++count;*slot=std::move(next);return true;
    }
    void clear(){for(auto& e:entries)drop(e);}
};
}
