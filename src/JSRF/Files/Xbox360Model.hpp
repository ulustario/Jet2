#pragma once
#include "Xbox360Disc.hpp"
#include "Xbox360Section.hpp"
#include <algorithm>
#include <vector>
#include <new>

namespace jet2::xbox360::disc {
// MUSASHI MeshLists.cpp CheckMeshLayout/TexCoordFloatCount/ConvertMeshVertices:
// I campi vertex sono DWORD numerici, compresi D3DCOLOR e blend indices packed.
// La conversione non riguarda texture/pixel o padding sconosciuto.
inline bool model_vertex_stride(std::uint32_t flags,std::uint32_t& stride) {
    auto kind=flags&0xE, sets=(flags>>8)&15;
    if ((kind!=2 && kind!=6 && !(kind==8 && (flags&0x1000))) || sets>4 ||
        (flags&~std::uint32_t(0x00FF1FDE))) return false;
    auto words=kind==2?3u:(kind==6?4u:5u);
    if (flags&0x10) words+=3;
    if (flags&0x40) ++words;
    if (flags&0x80) ++words;
    constexpr unsigned coords[4]={2,3,4,1};
    for (unsigned i=0;i<sets;++i) words+=coords[(flags>>(16+2*i))&3];
    stride=words*4; return true;
}
namespace model_detail {
enum class Kind { Node, Mesh, Vertex, Index, Material, Part, Sphere };
struct Range { std::size_t begin,end; Kind kind; std::size_t width; };
inline bool add(View v,std::vector<Range>& ranges,std::size_t at,std::size_t count,
                std::size_t stride,Kind kind,std::size_t width) {
    if (!count) return true;
    if (!at || at%width || !v.array(at,count,stride)) return false;
    ranges.push_back({at,at+count*stride,kind,width}); return true;
}
inline bool merge(std::vector<Range>& ranges) {
    std::sort(ranges.begin(),ranges.end(),[](auto a,auto b){return a.begin<b.begin;});
    std::size_t out=0;
    for (auto r:ranges) {
        if (out && r.begin<ranges[out-1].end) {
            auto& prev=ranges[out-1];
            // Riferimenti a materiali/vertici/sfere possono essere condivisi;
            // si leggono sempre i byte originali e si converte l'unione una volta.
            if (r.kind!=prev.kind || r.width!=prev.width) return false;
            prev.end=(std::max)(prev.end,r.end);
        } else ranges[out++]=r;
    }
    ranges.resize(out); return true;
}
}
// Restituisce una copia del MODELLO in layout disco a offset relativi nativi,
// non un albero di puntatori. Il costruttore ModelNodes già esistente può
// trasformarlo nei tipi nativi; la copia è separata dai dati originali.
inline std::uint8_t* copy_model_section(const void* data,std::size_t size) {
    using namespace model_detail;
    View header(data,size);
    std::uint32_t nodes=0;
    if (!header.fits(0,16) || !header.le32(4,nodes) || !nodes ||
        size>64*1024*1024 || !header.array(16,nodes,0x80) || nodes>16384) return nullptr;
    auto raw=static_cast<const std::uint8_t*>(data)+16;
    View v(raw,size-16);
    std::vector<Range> ranges{{0,std::size_t(nodes)*0x80,Kind::Node,4}};
    std::vector<std::uint8_t> seen(nodes);
    std::vector<std::uint32_t> todo{0};
    std::size_t visited=0;
    // Un albero non deve avere cicli, nodi duplicati o nodi non raggiungibili.
    while(!todo.empty()) {
        auto i=todo.back();todo.pop_back();
        if (seen[i]) return nullptr;
        seen[i]=1; ++visited;
        for (auto field:{0x60u,0x64u}) {
            std::uint32_t off=0;
            if (!v.le32(std::size_t(i)*0x80+field,off)) return nullptr;
            if (off) {
                if (off%0x80 || off/0x80>=nodes) return nullptr;
                todo.push_back(off/0x80);
            }
        }
    }
    if (visited!=nodes) return nullptr;
    std::uint64_t nativeBytes=std::uint64_t(nodes)*128;
    for (std::size_t i=0;i<nodes;++i) {
        auto at=i*0x80;
        std::uint32_t mesh=0,materials=0,matCount=0,parts=0,partCount=0;
        if (!v.le32(at,mesh) || !v.le32(at+4,materials)|| !v.le32(at+0x6C,matCount) ||
            !v.le32(at+0x70,parts)|| !v.le32(at+0x74,partCount)) return nullptr;
        nativeBytes += (mesh?32:0) + std::uint64_t(partCount)*32;
        if (nativeBytes>64*1024*1024) return nullptr;
        if (materials && !partCount) matCount=1; // CollectTextures originale
        if ((matCount && !materials) || (partCount && !parts) ||
            !add(v,ranges,materials,matCount,20,Kind::Material,4) ||
            !add(v,ranges,parts,partCount,32,Kind::Part,4)) return nullptr;
        std::uint32_t vertices=0,vc=0,flags=0,stride=0,indices=0,ic=0,primitive=0;
        if (mesh) {
            if (!add(v,ranges,mesh,1,32,Kind::Mesh,4) ||
                !v.le32(mesh,vertices)||!v.le32(mesh+4,vc)||!v.le32(mesh+8,flags)||
                !v.le32(mesh+12,stride)||!v.le32(mesh+16,indices)||!v.le32(mesh+20,ic)||
                !v.le32(mesh+24,primitive)) return nullptr;
            std::uint32_t expected=0;
            if (!model_vertex_stride(flags,expected) || stride!=expected || primitive>2 ||
                !add(v,ranges,vertices,vc,stride,Kind::Vertex,4) ||
                !add(v,ranges,indices,ic,2,Kind::Index,2)) return nullptr;
            for (std::size_t j=0;j<ic;++j) {
                std::uint16_t idx=0;
                if (!v.le16(std::size_t(indices)+2*j,idx) || idx>=vc) return nullptr;
            }
        }
        for (std::size_t j=0;j<partCount;++j) {
            auto p=std::size_t(parts)+32*j;
            std::uint32_t sphere=0,first=0,triangles=0;
            std::int32_t mat=0;
            if (!v.le32(p,triangles)||!v.le32(p+4,first)||
                !v.integer(p+16,Order::Little,mat)||!v.le32(p+28,sphere) ||
                (mat < -1 || (materials && mat>=0 && std::uint32_t(mat)>=matCount))) return nullptr;
            if (sphere && sphere!=0xFFFFFFFF && sphere!=0xCDCDCDCD &&
                !add(v,ranges,sphere,1,16,Kind::Sphere,4)) return nullptr;
            if (mesh && ic && primitive<=1) {
                auto needed=primitive==0?std::uint64_t(triangles)*3:std::uint64_t(triangles)+2;
                if (first>ic || needed>std::uint64_t(ic-first)) return nullptr;
            }
        }
    }
    if (!merge(ranges)) return nullptr;
    auto out=static_cast<std::uint8_t*>(::operator new(size));
    if (!out) return nullptr;
    std::memcpy(out,data,size);
    std::memcpy(out+4,&nodes,4);
    for (auto r:ranges) {
        for (auto at=r.begin;at<r.end;at+=r.width) {
            if (r.width==4) {
                std::uint32_t x=0;v.le32(at,x);std::memcpy(out+16+at,&x,4);
            } else {
                std::uint16_t x=0;v.le16(at,x);std::memcpy(out+16+at,&x,2);
            }
        }
    }
    return out;
}
// ParsePlayerDat originale: 10 gruppi (coppie partTexture/model + texture).
// Restituisce una vista bounded, senza cambiare container o blob texture.
enum class PlayerDatKind { PartKeys, Model, Texture };
struct PlayerDatRecord { std::size_t section,index; PlayerDatKind kind; const std::uint8_t* data; std::size_t size; };
inline bool player_dat_records(const void* data,std::size_t size,std::vector<PlayerDatRecord>& result) {
    constexpr std::size_t limits[]={13,13,1,1,1,1,10,10,10,1};
    SectionCursor top;
    if (!top.open(data,size)) return false;
    std::vector<PlayerDatRecord> next;
    SectionEntry outer{};
    std::size_t i=0;
    while(top.next(outer)) {
        if (outer.payload && i<10) {
            SectionCursor child;
            if (!child.open(outer.payload,outer.size)) return false;
            std::size_t j=0,textureCount=0;
            SectionEntry rec{};
            while(child.next(rec)) {
                if (rec.payload) {
                    if (i==8 && ++textureCount>limits[i]) return false; // original textureKeys[10]
                    if (j<limits[i] || i==8) {
                        auto kind=i>=8?PlayerDatKind::Texture:((i&1)?PlayerDatKind::Model:PlayerDatKind::PartKeys);
                        if (kind==PlayerDatKind::PartKeys && rec.size%4) return false;
                        if (kind==PlayerDatKind::Model && rec.size<16) return false;
                        if (kind==PlayerDatKind::Texture) {
                            TextureHeader h{};
                            if (!texture_header(View(rec.payload,rec.size),h)) return false;
                        }
                        next.push_back({i,j,kind,rec.payload,rec.size});
                    }
                }
                ++j;
            }
        }
        ++i;
    }
    result.swap(next);return true;
}
inline std::uint32_t* copy_player_part_keys(const void* data,std::size_t size) {
    View v(data,size);
    std::uint32_t count=0;
    if (!size || size%4 || !v.fits(0,size) || size>64*1024*1024 || !v.le32(0,count) || count>size/4-1) return nullptr;
    auto out=static_cast<std::uint32_t*>(::operator new(size));
    if (!out) return nullptr;
    for(std::size_t i=0;i<size/4;++i) v.le32(i*4,out[i]);
    return out;
}
} // namespace jet2::xbox360::disc
