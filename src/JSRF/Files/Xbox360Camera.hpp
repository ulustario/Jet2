#pragma once
#include "Xbox360Motion.hpp"

namespace jet2::xbox360::disc {
// CameraDisc (0x0C), CameraPathDisc (0x20), quattro array di keyframe.
// Le coordinate Z si negano come in RelocateCameraMotion originale.
// Nessuna scrittura sul file: il risultato vive in una sola allocazione nativa.
template<class Anim, class Path, class VectorKey, class ValueKey>
Anim* build_camera_copy(const void* data, std::size_t size) {
    static_assert(std::is_trivially_destructible_v<Anim> && std::is_trivially_destructible_v<Path>);
    static_assert(std::is_trivially_destructible_v<VectorKey> && std::is_trivially_destructible_v<ValueKey>);
    View v(data,size);
    CameraHeader h{};
    if (!camera_header(v,h) || h.path<12 || !h.frames) return nullptr;

    std::uint32_t starts[4]{}, counts[4]{};
    constexpr std::size_t strides[4]={16,16,8,8};
    constexpr std::size_t nativeStrides[4]={sizeof(VectorKey),sizeof(VectorKey),sizeof(ValueKey),sizeof(ValueKey)};
    constexpr std::size_t alignments[4]={alignof(VectorKey),alignof(VectorKey),alignof(ValueKey),alignof(ValueKey)};
    for (std::size_t i=0;i<4;++i) {
        if (!v.le32(std::size_t(h.path)+4*i,starts[i]) ||
            !v.le32(std::size_t(h.path)+16+4*i,counts[i])) return nullptr;
    }
    std::size_t total=sizeof(Anim), pathAt=0, arraysAt[4]{};
    if (!reserve_aligned(total,1,sizeof(Path),alignof(Path),pathAt)) return nullptr;
    // Preflight di tutti i campi: offset relativi a CameraDisc, non al container.
    for (std::size_t i=0;i<4;++i) {
        if (!counts[i]) continue; // i campi offset dei canali assenti non sono letti
        auto from=std::size_t(starts[i]);
        if (from<12 || !v.array(from,counts[i],strides[i])) return nullptr;
        const auto end=from+std::size_t(counts[i])*strides[i];
        if (from<std::size_t(h.path)+32 && end>h.path) return nullptr;
        if (!reserve_aligned(total,counts[i],nativeStrides[i],alignments[i],arraysAt[i])) return nullptr;
    }
    // Limite conservativo contro allocazioni sproporzionate.
    if (total>64*1024*1024) return nullptr;
    // Il sampler usa differenze unsigned tra tempi: controlla l'ordine prima.
    for (std::size_t i=0;i<4;++i) {
        std::uint32_t last=0;
        for (std::size_t j=0;j<counts[i];++j) {
            std::uint32_t now=0;
            if (!v.le32(std::size_t(starts[i])+j*strides[i],now) || (j && now<last)) return nullptr;
            last=now;
        }
    }
    auto bytes=static_cast<std::uint8_t*>(::operator new(total));
    if (!bytes) return nullptr;
    auto anim=::new (bytes) Anim{};
    auto path=::new (bytes+pathAt) Path{};
    anim->path=path;
    anim->frames=h.frames;
    anim->version=static_cast<short>(h.version);
    auto vectors=[&](std::size_t i) -> VectorKey* {
        if (!counts[i]) return nullptr;
        auto out=reinterpret_cast<VectorKey*>(bytes+arraysAt[i]);
        for (std::size_t j=0;j<counts[i];++j) {
            auto record=std::size_t(starts[i])+j*16;
            auto p=::new (out+j) VectorKey{};
            v.integer(record,Order::Little,p->time);
            v.f32(record+4,p->value.x); v.f32(record+8,p->value.y);
            v.f32(record+12,p->value.z); p->value.z*=-1.0f;
        }
        return out;
    };
    auto values=[&](std::size_t i) -> ValueKey* {
        if (!counts[i]) return nullptr;
        auto out=reinterpret_cast<ValueKey*>(bytes+arraysAt[i]);
        for (std::size_t j=0;j<counts[i];++j) {
            auto record=std::size_t(starts[i])+j*8;
            auto p=::new (out+j) ValueKey{};
            v.integer(record,Order::Little,p->time);
            v.integer(record+4,Order::Little,p->value);
        }
        return out;
    };
    path->position=vectors(0); path->positionCount=counts[0];
    path->target=vectors(1); path->targetCount=counts[1];
    path->roll=values(2); path->rollCount=counts[2];
    path->fov=values(3); path->fovCount=counts[3];
    return anim;
}
} // namespace jet2::xbox360::disc
