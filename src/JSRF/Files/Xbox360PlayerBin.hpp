#pragma once
#include "Xbox360MiscBin.hpp"

namespace jet2::xbox360::disc {
// PlayerFile.hpp e WidePeople.hpp documentano questi layout fissi.
// La copia resta byte-layout originale ma le sole regioni numeriche tipizzate
// diventano native. Le parti di animazione (quattro BYTE), pad e flag restano raw.
constexpr std::size_t player_stats_size=0x2D68, player_tables_size=0xAF4;
inline void native_words(View v,std::uint8_t* out,std::size_t offset,std::size_t count) {
    for(std::size_t i=0;i<count;++i) {
        std::uint32_t x=0;
        v.le32(offset+4*i,x);
        std::memcpy(out+offset+4*i,&x,4);
    }
}
inline std::uint8_t* copy_player_stats(const void* data,std::size_t size) {
    View v(data,size);
    if (!v.fits(0,player_stats_size) || size>64*1024*1024) return nullptr;
    std::uint32_t parts=0,count=0;
    if (!v.le32(0xB40,parts) || !v.le32(0xB44,count)) return nullptr;
    // ColliderSpherePart: sette float e due UINT (0x24 byte).
    // CPlayer::SetupSphereQuery indicizza g_sphereColliderPartIds[12]
    // con partCnt del PlayerStatsBlock. Non estendere questo limite
    // agli altri formati di collider, che hanno contratti diversi.
    if (count>12 || (count && !parts) || (parts && (parts<player_stats_size || parts%4 || !v.array(parts,count,0x24)))) return nullptr;
    auto out=static_cast<std::uint8_t*>(::operator new(size));
    if (!out) return nullptr;
    std::memcpy(out,data,size);
    native_words(v,out,0,0xB58/4); // PlayerStats, probePoints, sphere (offset e count inclusi)
    native_words(v,out,0x1328,(0x1648-0x1328)/4); // AttachPoint
    for (std::size_t i=0;i<10;++i) {
        auto at=0x1648+i*0x250;
        native_words(v,out,at,0x44/4); // PlayerPart: float/UINT/BOOL
        for (std::size_t j=0;j<8;++j)
            native_words(v,out,at+0x50+j*0x20,0x18/4); // PlayerPartBone, escluso padding
    }
    if (count) native_words(v,out,parts,std::size_t(count)*9);
    return out;
}
inline std::uint8_t* copy_player_tables(const void* data,std::size_t size) {
    View v(data,size);
    if (!v.fits(0,player_tables_size) || size>64*1024*1024) return nullptr;
    std::uint32_t lists=0;
    if (!v.le32(0xAF0,lists) || lists>31) return nullptr;
    for (std::size_t i=0;i<lists;++i) {
        std::uint32_t flags=0,count=0;
        auto at=0x900+i*16;
        if (!v.le32(at+4,flags) || !v.le32(at+8,count)) return nullptr;
        // I flag sono quattro BYTE per frame, non una parola da scambiare.
        if ((count && !flags) || (flags && (flags<player_tables_size || !v.array(flags,count,4)))) return nullptr;
    }
    auto out=static_cast<std::uint8_t*>(::operator new(size));
    if (!out) return nullptr;
    std::memcpy(out,data,size);
    native_words(v,out,0,player_tables_size/4); // solo tabelle numeriche e metadati dei flag
    return out;
}
// Primo record delle sottosezioni 0 (stats) e 3 (tables). Le animazioni
// vengono gestite dal medesimo decoder Misc.bin con indici 1 e 2.
inline bool player_parameter_records(const void* data,std::size_t size,AnimationRecord& stats,AnimationRecord& tables) {
    SectionCursor top;
    if (!top.open(data,size)) return false;
    AnimationRecord s{},t{};
    SectionEntry outer{};
    std::size_t i=0;
    while(top.next(outer)) {
        if (outer.payload && (i==0 || i==3)) {
            SectionCursor nested;
            SectionEntry rec{};
            if (!nested.open(outer.payload,outer.size)) return false;
            if (nested.next(rec) && rec.payload) {
                if (i==0) s={rec.payload,rec.size};
                else t={rec.payload,rec.size};
            }
        }
        ++i;
    }
    stats=s; tables=t; return true;
}
// Le copie normalizzate conservano gli offset relativi per i lettori wide.
// Il layout PPC32, invece, viene consumato direttamente come PlayerStatsBlock
// e PlayerTables. Applicare una sola volta, dopo la validazione di tutti i record.
inline void bind_player_offset(std::uint8_t* field,std::uint32_t base) {
    std::uint32_t offset;
    std::memcpy(&offset,field,sizeof offset);
    if(offset) {
        const std::uint32_t address=base+offset;
        std::memcpy(field,&address,sizeof address);
    }
}
inline void bind_player_tables(std::uint8_t* block,std::uint32_t base) {
    std::uint32_t lists;
    std::memcpy(&lists,block+0xAF0,sizeof lists);
    for(std::size_t i=0;i<lists;++i)bind_player_offset(block+0x904+i*16,base);
}
template<class Motion,class Bone,class Vec,class Angles,class Cam,class Path,class VK,class SK,
         class Stats,class Tables,std::size_t Motions,std::size_t Cameras,class Owner>
bool load_player_bin(const void* data,std::size_t size,Stats*& stats,Tables*& tables,
                     Motion* (&motions)[Motions],Cam* (&cameras)[Cameras],Owner owner) {
    AnimationRecord sr{},tr{};
    if (!player_parameter_records(data,size,sr,tr) || (sr.data && stats) || (tr.data && tables)) return false;
    std::uint8_t* s=nullptr;
    std::uint8_t* t=nullptr;
    if (sr.data) {
        s=copy_player_stats(sr.data,sr.size);
        if (!s) return false;
    }
    if (tr.data) {
        t=copy_player_tables(tr.data,tr.size);
        if (!t) { if (s) ::operator delete(s); return false; }
    }
    if (!load_misc_animations<Motion,Bone,Vec,Angles,Cam,Path,VK,SK>(data,size,motions,cameras,owner,1,2)) {
        if (s) ::operator delete(s);
        if (t) ::operator delete(t);
        return false;
    }
    if constexpr(sizeof(void*)==4) {
        if(s)bind_player_offset(s+0xB40,static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(s)));
        if(t)bind_player_tables(t,static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(t)));
    }
    if (s) {
        if constexpr(std::is_invocable_v<Owner,const void*,void*,std::size_t>) owner(sr.data,s,sr.size);
        else owner(sr.data,s);
        stats=reinterpret_cast<Stats*>(s);
    }
    if (t) {
        if constexpr(std::is_invocable_v<Owner,const void*,void*,std::size_t>) owner(tr.data,t,tr.size);
        else owner(tr.data,t);
        tables=reinterpret_cast<Tables*>(t);
    }
    return true;
}
} // namespace jet2::xbox360::disc
