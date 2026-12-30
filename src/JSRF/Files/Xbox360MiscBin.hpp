#pragma once
#include "Xbox360Section.hpp"
#include "Xbox360Camera.hpp"

namespace jet2::xbox360::disc {
// Vista nativa dei riferimenti a due sottosezioni di animazioni.
// Non modifica i metadati LE: tutte le dimensioni sono relative alla sezione
// padre. Il prefisso delle camera .bin (8 byte) appartiene all'entry esterna.
struct AnimationRecord {
    const std::uint8_t* data=nullptr;
    std::size_t size=0;
};
template<std::size_t Motions, std::size_t Cameras>
bool animation_sections(const void* bytes, std::size_t size,
                        std::uint32_t motionSection, std::uint32_t cameraSection,
                        AnimationRecord (&motions)[Motions], AnimationRecord (&cameras)[Cameras]) {
    if (motionSection==cameraSection) return false;
    SectionCursor top;
    if (!top.open(bytes,size)) return false;
    AnimationRecord m[Motions]{}, c[Cameras]{};
    SectionEntry outer{};
    std::uint32_t i=0;
    while (top.next(outer)) {
        if (outer.payload && (i==motionSection || i==cameraSection)) {
            SectionCursor inner;
            if (!inner.open(outer.payload,outer.size)) return false;
            SectionEntry rec{};
            std::size_t j=0;
            while (inner.next(rec)) {
                if (rec.payload) {
                    if (i==motionSection && j<Motions) {
                        m[j]={rec.payload,rec.size};
                    } else if (i==cameraSection && j<Cameras) {
                        if (rec.size<8) return false;
                        c[j]={rec.payload+8,rec.size-8};
                    }
                }
                ++j;
            }
        }
        ++i;
    }
    // Pubblica la vista solo dopo il preflight di tutte le tabelle interessate.
    for (std::size_t j=0;j<Motions;++j) motions[j]=m[j];
    for (std::size_t j=0;j<Cameras;++j) cameras[j]=c[j];
    return true;
}

// Misc.bin contiene solo i tipi 0 (motion) e 1 (camera) gestiti dal parser.
// Il callback owner registra ogni copia sul blocco originale con WideOwn;
// in caso di errore nessun puntatore esce e tutte le copie intermedie sono liberate.
template<class Motion,class Bone,class Vec,class Angles,
         class Cam,class Path,class VK,class SK,
         std::size_t Motions,std::size_t Cameras,class Owner>
bool load_misc_animations(const void* bytes,std::size_t size,
                          Motion* (&motions)[Motions],Cam* (&cameras)[Cameras],Owner owner,
                          std::uint32_t motionSection=0,std::uint32_t cameraSection=1) {
    AnimationRecord mr[Motions]{},cr[Cameras]{};
    if (!animation_sections(bytes,size,motionSection,cameraSection,mr,cr)) return false;
    // Il parser originale scrive solo negli slot presenti e parte da una
    // tabella inizializzata a zero. Evita doppie registrazioni al retry.
    for (std::size_t i=0;i<Motions;++i) if (mr[i].data && motions[i]) return false;
    for (std::size_t i=0;i<Cameras;++i) if (cr[i].data && cameras[i]) return false;
    Motion* m[Motions]{};
    Cam* c[Cameras]{};
    auto fail=[&] {
        for (auto p:m) if (p) ::operator delete(p);
        for (auto p:c) if (p) ::operator delete(p);
        return false;
    };
    for (std::size_t i=0;i<Motions;++i) if (mr[i].data) {
        m[i]=build_motion_copy<Motion,Bone,Vec,Angles>(mr[i].data,mr[i].size);
        if (!m[i]) return fail();
    }
    for (std::size_t i=0;i<Cameras;++i) if (cr[i].data) {
        c[i]=build_camera_copy<Cam,Path,VK,SK>(cr[i].data,cr[i].size);
        if (!c[i]) return fail();
    }
    for (std::size_t i=0;i<Motions;++i) if (m[i]) {
        owner(mr[i].data,m[i]); motions[i]=m[i];
    }
    for (std::size_t i=0;i<Cameras;++i) if (c[i]) {
        owner(cr[i].data,c[i]); cameras[i]=c[i];
    }
    return true;
}
} // namespace jet2::xbox360::disc
