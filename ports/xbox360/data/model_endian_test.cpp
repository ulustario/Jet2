#include "../../../src/JSRF/Files/Xbox360Model.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
template<class T> T read_native(const void* p,std::size_t offset) {
    T x{};std::memcpy(&x,static_cast<const std::uint8_t*>(p)+offset,sizeof x);return x;
}
int main() {
    // Due nodi: root senza mesh, child con mesh, tre vertex DWORD packed, materiale e parte.
    constexpr std::size_t total=424;
    std::array<std::uint8_t,total+1> file{};
    auto raw=file.data()+1;
    Writer w(raw,total);
    auto u=[&](std::size_t p,std::uint32_t x){assert(w.integer(p,Order::Little,x));};
    auto h=[&](std::size_t p,std::uint16_t x){assert(w.integer(p,Order::Little,x));};
    auto f=[&](std::size_t p,float x){assert(w.floating(p,Order::Little,x));};
    u(4,2);
    auto m=[&](std::size_t p,std::uint32_t x){u(16+p,x);};
    auto mf=[&](std::size_t p,float x){f(16+p,x);};
    m(0x60,128);mf(0x10,-2.5f);mf(0x20,1);
    m(128,256);m(132,344);m(128+0x6C,1);m(128+0x70,364);m(128+0x74,1);
    m(256,288);m(260,3);m(264,0x1006);m(268,16);m(272,336);m(276,3);m(280,0);
    for (std::size_t i=0;i<3;++i) {
        auto at=288+i*16;
        mf(at,float(i));mf(at+4,-1);mf(at+8,2);m(at+12,0xA1B2C3D4);
        h(16+336+i*2,static_cast<std::uint16_t>(i));
    }
    m(344,0xFF112233);m(348,0x12345678);mf(360,12.5f);
    m(364,1);m(368,0);m(380,0);m(392,0xFFFFFFFF);
    // Gap 342..344 e trailer 396..408 devono restare raw.
    raw[16+342]=0xA5;raw[16+343]=0x5A;raw[16+396]=0x11;raw[16+397]=0x22;
    auto saved=file;
    auto load=[&](std::size_t n){return copy_model_section(raw,n);};
    auto copy=load(total);assert(copy && file==saved);
    assert(read_native<std::uint32_t>(copy,4)==2 && read_native<float>(copy,16+0x10)==-2.5f);
    assert(read_native<std::uint32_t>(copy,16+0x60)==128 && read_native<std::uint32_t>(copy,16+128)==256);
    assert(read_native<std::uint32_t>(copy,16+288+12)==0xA1B2C3D4);
    assert(read_native<std::uint16_t>(copy,16+336+4)==2 && read_native<std::uint32_t>(copy,16+344)==0xFF112233);
    assert(read_native<float>(copy,16+360)==12.5f && read_native<std::uint32_t>(copy,16+392)==0xFFFFFFFF);
    assert(copy[16+342]==0xA5 && copy[16+343]==0x5A && copy[16+396]==0x11);
    ::operator delete(copy);
    std::uint32_t stride=0;assert(model_vertex_stride(0x1006,stride)&&stride==16);
    assert(model_vertex_stride(0x1008|0x10|0x40|0x200|0x000D0000,stride) && stride==(5+3+1+3+1)*4);
    assert(!model_vertex_stride(0x20|2,stride));
    m(128+0x60,128);assert(!load(total));file=saved; // ciclo
    m(0x60,129);assert(!load(total));file=saved;
    m(128+0x70,0xFFFFFF00);assert(!load(total));file=saved;
    m(268,20);assert(!load(total));file=saved;
    m(264,0x2020);assert(!load(total));file=saved;
    h(16+336+4,3);assert(!load(total));file=saved;
    m(272,288);assert(!load(total));file=saved; // overlap indici/vertici
    m(364,2);assert(!load(total));file=saved;
    assert(!load(16+395)); // ultimo campo parte troncato
    // Player.dat: sezione 0 key array, 1 model, 8 texture (payload non alterato).
    constexpr std::size_t keysAt=160, modelAt=keysAt+40, texAt=modelAt+32+total, outerSize=texAt+32+36;
    std::array<std::uint8_t,outerSize+1> outer{};
    auto d=outer.data()+1; Writer p(d,outerSize);
    auto pu=[&](std::size_t o,std::uint32_t x){assert(p.integer(o,Order::Little,x));};
    pu(4,9);
    for(std::size_t i=0;i<9;++i) pu(16+i*16+4,32+i*16);
    pu(16,keysAt);pu(24,40);
    pu(32,modelAt);pu(40,32+total);
    pu(16+8*16,texAt);pu(16+8*16+8,68);
    pu(keysAt+4,1);pu(keysAt+16,32);pu(keysAt+24,8);
    pu(keysAt+32,1);pu(keysAt+36,0xAABBCCDD);
    pu(modelAt+4,1);pu(modelAt+16,32);pu(modelAt+24,total);
    std::memcpy(d+modelAt+32,raw,total);
    pu(texAt+4,1);pu(texAt+16,32);pu(texAt+24,36);
    pu(texAt+32,0x12345678);
    assert(p.integer(texAt+32+0x14,Order::Little,std::uint16_t(4)));
    assert(p.integer(texAt+32+0x16,Order::Little,std::uint16_t(4)));
    d[texAt+64]=0xAB; d[texAt+65]=0xCD;
    auto outerSaved=outer;
    std::vector<PlayerDatRecord> records;
    assert(player_dat_records(d,outerSize,records) && records.size()==3 && outer==outerSaved);
    auto keys=copy_player_part_keys(records[0].data,records[0].size);
    assert(keys && keys[0]==1 && keys[1]==0xAABBCCDD);::operator delete(keys);
    copy=copy_model_section(records[1].data,records[1].size);assert(copy);::operator delete(copy);
    assert(records[2].kind==PlayerDatKind::Texture && records[2].data[32]==0xAB && records[2].data[33]==0xCD);
    pu(keysAt+24,7);assert(!player_dat_records(d,outerSize,records) && records.size()==3);
    pu(keysAt+24,8);pu(keysAt+32,2);assert(!copy_player_part_keys(d+keysAt+32,8));
    std::puts("Xbox360 bounded model/FVF/index/material/Player.dat PASS");
    return 0;
}
