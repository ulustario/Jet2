// Workload sintetico deterministico, non copie o imitazioni di livelli del gioco.
#include "../../../src/JSRF/Files/Xbox360EventAssets.hpp"
#include "../../../src/JSRF/Files/Xbox360Mark.hpp"
#include "../../../src/JSRF/Files/Xbox360MissionBin.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#ifndef JET2_ASSET_SCALE
#define JET2_ASSET_SCALE 1
#endif
static_assert(JET2_ASSET_SCALE>=1&&JET2_ASSET_SCALE<=4);
namespace {
using namespace jet2::xbox360::disc;
constexpr unsigned scale=JET2_ASSET_SCALE;
constexpr unsigned nodeCount=64*scale,vertexCount=4092,stride=32;
constexpr unsigned meshBytes=32+vertexCount*(stride+2);
constexpr size_t modelBytes=16+nodeCount*(0x80+meshBytes);
static_assert(nodeCount<=16384 && modelBytes<64*1024*1024);
static_assert(vertexCount<=65535 && vertexCount%3==0);
std::uint32_t native32(const void* ptr){std::uint32_t x;std::memcpy(&x,ptr,4);return x;}
std::uint16_t native16(const void* ptr){std::uint16_t x;std::memcpy(&x,ptr,2);return x;}
void dense_model(){
    std::vector<std::uint8_t> disk(modelBytes+1);auto raw=disk.data()+1;Writer w(raw,modelBytes);
    auto u=[&](size_t o,std::uint32_t x){assert(w.integer(o,Order::Little,x));};
    u(4,nodeCount);
    for(unsigned n=0;n<nodeCount;++n){
        const unsigned node=n*0x80,mesh=nodeCount*0x80+n*meshBytes,vertex=mesh+32,index=vertex+vertexCount*stride;
        u(16+node,mesh);
        if(n+1<nodeCount)u(16+node+0x60,node+0x80);
        u(16+mesh,vertex);u(16+mesh+4,vertexCount);u(16+mesh+8,0x112);u(16+mesh+12,stride);
        u(16+mesh+16,index);u(16+mesh+20,vertexCount);u(16+mesh+24,0);
        for(unsigned v=0;v<vertexCount;++v){
            // Numeri finite, geometria inventata; schema FVF XYZ,NORMAL,TEX1.
            for(unsigned k=0;k<8;++k)
                assert(w.floating(16+vertex+v*stride+4*k,Order::Little,float((n*17+v*3+k)%4093)*0.125f));
            assert(w.integer(16+index+v*2,Order::Little,static_cast<std::uint16_t>(v)));
        }
    }
    auto native=copy_model_section(raw,modelBytes);assert(native);
    assert(native32(native+4)==nodeCount);
    std::uint64_t total=0;
    for(unsigned n=0;n<nodeCount;++n){
        const unsigned mesh=nodeCount*0x80+n*meshBytes,vertex=mesh+32,index=vertex+vertexCount*stride;
        assert(native32(native+16+mesh+4)==vertexCount&&native32(native+16+mesh+12)==stride);
        for(unsigned v=0;v<vertexCount;++v){
            const auto idx=native16(native+16+index+2*v);assert(idx==v);total+=idx;
            for(unsigned k=0;k<8;++k){
                float f=0;std::memcpy(&f,native+16+vertex+v*stride+4*k,4);
                assert(f==float((n*17+v*3+k)%4093)*0.125f);
            }
        }
    }
    assert(total==std::uint64_t(nodeCount)*vertexCount*(vertexCount-1)/2);
    ::operator delete(native);
    std::printf("dense model: %u nodes, %u vertices, %u indices, input=%zu bytes, simultaneous input+copy=%zu bytes\n",
        nodeCount,nodeCount*vertexCount,nodeCount*vertexCount,modelBytes,2*modelBytes);
}
void dense_mission(){
    constexpr std::uint32_t n=512*scale,base=0x220,lists=base+n*0x20,keys=8,size=lists+n*keys*4;
    std::vector<std::uint8_t> disk(size+1),native(size);auto raw=disk.data()+1;Writer w(raw,size);
    auto u=[&](size_t off,std::uint32_t x){assert(w.integer(off,Order::Little,x));};
    u(0,5);u(0x34,base);u(0x38,n);raw[0x19C]=0xAA;
    for(unsigned i=0;i<n;++i){
        auto r=base+i*0x20,k=lists+i*keys*4;
        u(r,i%33);u(r+8,k);u(r+12,keys);
        for(unsigned j=0;j<keys;++j)u(k+j*4,0x12340000+i*keys+j);
    }
    MissionBinPlan p;assert(mission_bin_plan(raw,size,p));assert(normalize_mission_bin(raw,size,p,native.data()));
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<keys;++j)
        assert(native32(native.data()+lists+(i*keys+j)*4)==0x12340000+i*keys+j);
    assert(native[0x19C]==0xAA);
    std::printf("dense mission: %u resource records, %u DWORD keys, input=%u bytes\n",n,n*keys,size);
}
void dense_effect(){
    constexpr std::size_t n=256*scale,params=64,tex=params+8+n*0x670,model=tex+32,size=model+32;
    static_assert(n<=4096);
    std::vector<std::uint8_t> disk(size+1);auto raw=disk.data()+1;Writer w(raw,size);
    auto u=[&](size_t o,std::uint32_t x){assert(w.integer(o,Order::Little,x));};
    u(20,tex);u(params+4,n);u(tex+4,model);
    for(size_t i=0;i<n;++i){
        const auto at=params+12+i*0x670;
        raw[at+0x20]=static_cast<std::uint8_t>(i);
        assert(w.floating(at+0x100,Order::Little,float(i)*0.25f));u(at+0x658,0xABCD1234);
    }
    EffectDatPlan p;assert(effect_dat_plan(raw,size,false,1,p)&&p.records[0].params.size()==n);
    std::vector<std::uint8_t> native(n*0x66C);
    for(size_t i=0;i<n;++i){
        auto out=native.data()+i*0x66C;
        assert(effect_params_native(p.records[0].params[i],out));
        float f=0;memcpy(&f,out+0x100,4);assert(f==float(i)*0.25f&&out[0x20]==static_cast<std::uint8_t>(i));
        assert(native32(out+0x658)==0);
    }
    std::printf("dense effect: %zu records, input=%zu bytes, native=%zu bytes\n",n,size,native.size());
}
void dense_mark(){
    constexpr unsigned n=128,keys=64*scale,payload=4+keys*4,head=16+16*n,size=head+n*payload;
    static_assert(n<=137);
    std::vector<std::uint8_t> disk(size+1);auto raw=disk.data()+1;Writer w(raw,size);
    auto u=[&](size_t o,std::uint32_t x){assert(w.integer(o,Order::Little,x));};
    u(4,n);
    for(unsigned i=0;i<n;++i){
        const auto entry=16+i*16,at=head+i*payload;
        u(entry,at);if(i+1<n)u(entry+4,entry+16);u(entry+8,payload);
        u(at,keys);for(unsigned j=0;j<keys;++j)u(at+4+j*4,i*keys+j+1);
    }
    MarkPlan p;assert(mark_plan(raw,size,MarkPayload::Keys,137,p)&&p.records.size()==n);
    for(unsigned i=0;i<n;++i){
        auto r=p.records[i];auto k=copy_player_part_keys(r.data,r.size);assert(k&&k[0]==keys);
        for(unsigned j=0;j<keys;++j)assert(k[j+1]==i*keys+j+1);
        ::operator delete(k);
    }
    std::printf("dense mark: %u entries, %u keys, input=%u bytes\n",n,n*keys,size);
}
}
int run_dense_assets_test(){
    dense_model();dense_mission();dense_effect();dense_mark();
    return 0;
}
