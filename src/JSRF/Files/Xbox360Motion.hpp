#pragma once
#include "Xbox360Disc.hpp"
#include <new>
#include <type_traits>

namespace jet2::xbox360::disc {
// eANIMCHANNEL in KeyframeAnimation.hpp e BoneKeysDisc in WideFiles.hpp.
constexpr std::uint32_t channel_translation=0x01, channel_scale=0x04, channel_rotation=0x10;
constexpr std::uint32_t channel_mask=channel_translation|channel_scale|channel_rotation;
struct BoneHeader {
    std::uint32_t channels=0, translation=0, rotation=0, scale=0;
};
inline bool bone_header(View v, const MotionHeader& h, std::size_t i, BoneHeader& b) {
    if (i>=h.bones || !v.array(h.keys,h.bones,16)) return false;
    auto at=std::size_t(h.keys)+16*i;
    BoneHeader x{};
    if (!v.le32(at,x.channels) || !v.le32(at+4,x.translation) ||
        !v.le32(at+8,x.rotation) || !v.le32(at+12,x.scale)) return false;
    b=x; return true;
}
inline bool reserve_aligned(std::size_t& total, std::size_t count,
                            std::size_t stride, std::size_t align,
                            std::size_t& offset) {
    constexpr auto max=(std::numeric_limits<std::size_t>::max)();
    auto pad=(align-total%align)%align;
    if (pad>max-total || count>(max-total-pad)/stride) return false;
    offset=total+pad; total=offset+count*stride;
    return true;
}
// Motion e Bone sono le strutture native del gioco, non la forma su disco.
// Una sola allocazione, incluso l'array key e le pose convertite: il loader
// Progress può liberare il blocco con lo stesso operator delete di sempre.
// I dati assenti hanno puntatori nulli e il relativo flag di canale a zero.
template<class Motion, class Bone, class Vec, class Angles>
Motion* build_motion_copy(const void* data, std::size_t size, std::size_t spareBones=32) {
    static_assert(sizeof(Vec)==12 && sizeof(Angles)==6);
    static_assert(std::is_trivially_destructible_v<Motion> && std::is_trivially_destructible_v<Bone>);
    static_assert(std::is_trivially_destructible_v<Vec> && std::is_trivially_destructible_v<Angles>);
    View v(data,size);
    MotionHeader h{};
    if (!motion_header(v,h) || !h.frames || h.frames>0x7FFF ||
        (h.channels & ~channel_mask) || (h.bones && h.keys<8)) return nullptr;
    if (spareBones>(std::numeric_limits<std::size_t>::max)()-h.bones) return nullptr;

    // Preflight: controllo tutti i riferimenti e la dimensione prima dell'allocazione.
    std::size_t total=sizeof(Motion), keysAt=0, off=0;
    auto allBones=std::size_t(h.bones)+spareBones;
    if (!reserve_aligned(total,allBones,sizeof(Bone),alignof(Bone),keysAt)) return nullptr;
    auto channel=[&](std::uint32_t mask,std::uint32_t bit,std::uint32_t from,
                    std::size_t stride,std::size_t nativeStride,std::size_t alignment) {
        if (!(mask&bit)) return true;
        if (from<8 || !v.array(from,h.frames,stride)) return false;
        // Gli array non possono reinterpretare la tabella BoneKeys come key.
        const auto end=std::size_t(from)+std::size_t(h.frames)*stride;
        const auto keysEnd=std::size_t(h.keys)+std::size_t(h.bones)*16;
        if (from<keysEnd && end>h.keys) return false;
        return reserve_aligned(total,h.frames,nativeStride,alignment,off);
    };
    for (std::size_t i=0; i<h.bones; ++i) {
        BoneHeader b{};
        if (!bone_header(v,h,i,b) || (b.channels&~channel_mask) ||
            (b.channels&~std::uint32_t(h.channels)) ||
            !channel(b.channels,channel_translation,b.translation,12,sizeof(Vec),alignof(Vec)) ||
            !channel(b.channels,channel_rotation,b.rotation,6,sizeof(Angles),alignof(Angles)) ||
            !channel(b.channels,channel_scale,b.scale,12,sizeof(Vec),alignof(Vec)))
            return nullptr;
    }
    // Limite conservativo: il target ha 512 MiB condivisi e non può
    // accettare espansioni patologiche da offset condivisi malformati.
    if (total>64*1024*1024) return nullptr;
    auto bytes=static_cast<std::uint8_t*>(::operator new(total));
    if (!bytes) return nullptr;
    auto motion=::new (bytes) Motion{};
    motion->channels=h.channels; motion->bones=h.bones; motion->frames=static_cast<short>(h.frames);
    auto keys=reinterpret_cast<Bone*>(bytes+keysAt);
    motion->keys=keys;
    for (std::size_t i=0; i<allBones; ++i) ::new (keys+i) Bone{};
    total=keysAt+allBones*sizeof(Bone);
    auto vectors=[&](std::uint32_t from, Vec*& out) {
        reserve_aligned(total,h.frames,sizeof(Vec),alignof(Vec),off);
        out=reinterpret_cast<Vec*>(bytes+off);
        for (std::size_t j=0;j<h.frames;++j) {
            auto record=std::size_t(from)+j*12;
            auto p=::new (out+j) Vec{};
            v.f32(record,p->x); v.f32(record+4,p->y); v.f32(record+8,p->z);
        }
    };
    for (std::size_t i=0;i<h.bones;++i) {
        BoneHeader b{}; bone_header(v,h,i,b);
        auto& key=keys[i];
        key.channels=b.channels;
        if (b.channels&channel_translation) vectors(b.translation,key.arrays.translation);
        if (b.channels&channel_rotation) {
            reserve_aligned(total,h.frames,sizeof(Angles),alignof(Angles),off);
            auto out=reinterpret_cast<Angles*>(bytes+off);
            key.arrays.rotation=out;
            for (std::size_t j=0;j<h.frames;++j) {
                auto record=std::size_t(b.rotation)+j*6;
                auto p=::new (out+j) Angles{};
                v.integer(record,Order::Little,p->x);
                v.integer(record+2,Order::Little,p->y);
                v.integer(record+4,Order::Little,p->z);
            }
        }
        if (b.channels&channel_scale) vectors(b.scale,key.arrays.scale);
    }
    return motion;
}
} // namespace jet2::xbox360::disc
