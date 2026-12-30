#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
namespace jet2::xbox360::disc {
// Native Resource records only; decoder verifies source ranges and count.
// CollectNearbyCharacters appends at most five forward and four backward
// distinct IDs. Conditions/writes are deliberately NOT evaluated here.
inline constexpr std::size_t mission_resource_limit=65536;
inline constexpr std::size_t nearby_character_limit=9;
template<class Resource>
bool mission_resource_bytes(const Resource* entries,std::size_t count,std::size_t& bytes) {
    bytes=0;
    if(count>mission_resource_limit || (count&&!entries)) return false;
    constexpr auto max_by_size=std::numeric_limits<std::size_t>::max()/sizeof(Resource);
    constexpr auto max_by_counter=std::numeric_limits<std::uint32_t>::max();
    constexpr auto max_entries=max_by_size<max_by_counter?max_by_size:max_by_counter;
    std::size_t capacity=0;
    for(std::size_t i=0;i<count;++i) {
        const auto type=static_cast<std::uint32_t>(entries[i].resType);
        if(type>=33) return false;
        const auto add=(type==2 && entries[i].dwResId==0xffffffffu)?nearby_character_limit:1;
        if(add>max_entries || capacity>max_entries-add) return false;
        capacity+=add;
    }
    // Preserve a nonnull allocation for an empty list (stock allocated +9).
    if(!capacity) capacity=1;
    if(capacity>max_entries) return false;
    bytes=capacity*sizeof(Resource);
    return true;
}
}
