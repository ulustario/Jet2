// Pointer-only D3D ABI: prova il bridge con range reali di dati sintetici.
// Il callback di test conosce esattamente i limiti delle tre allocazioni.
#include "../../../host/xbox360/native_vertex_bridge.hpp"
#include "../../../host/xbox360/decoded_geometry.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

static uint32_t bits(float v){uint32_t u;memcpy(&u,&v,4);return u;}
struct Regions {
    struct Range {const uint8_t* p;size_t bytes;};
    Range a[3]{};unsigned calls=0;
    bool operator()(const void* input,size_t n){
        ++calls;auto x=reinterpret_cast<uintptr_t>(input);
        for(auto r:a){
            auto p=reinterpret_cast<uintptr_t>(r.p);
            if(r.p&&x>=p&&x-p<=r.bytes&&n<=r.bytes-(x-p))return true;
        }
        return false;
    }
};
#ifdef JET2_VERTEX_BRIDGE_NATIVE_READ
extern "C" int IsBadReadPtr(const void*,uintptr_t);
#endif
extern "C" int jet2_native_vertex_bridge_regression(){
    using namespace jet2::xbox360;
    const uint32_t tokens[]={0x20000000,0x40320000,0x20000001,0x40400003,0x82000003,
        bits(1),bits(2),bits(3),bits(4),0xffffffff};
    float stream0[2][3]={{1,2,3},{4,5,6}};
    uint32_t stream1[2]={0xff123456,0x804080c0};
    Regions r{{{reinterpret_cast<const uint8_t*>(tokens),sizeof(tokens)},
               {reinterpret_cast<const uint8_t*>(stream0),sizeof(stream0)},
               {reinterpret_cast<const uint8_t*>(stream1),sizeof(stream1)}}};
    size_t words=0;
    assert(vertex_bridge::declaration_words(tokens,[&](auto p,auto n){return r(p,n);},words)&&words==sizeof(tokens)/4);
    fvf::Declaration d;assert(fvf::parse_vertex_declaration(tokens,words,d));
    assert(d.constants.size()==1&&d.constants[0].second.size()==4);
    // Terminatore non leggibile e costante troncata: niente letture fuori range.
    r.a[0].bytes=sizeof(tokens)-4;assert(!vertex_bridge::declaration_words(tokens,[&](auto p,auto n){return r(p,n);},words));
    r.a[0].bytes=sizeof(tokens)-12;assert(!vertex_bridge::declaration_words(tokens,[&](auto p,auto n){return r(p,n);},words));
    r.a[0].bytes=sizeof(tokens);
    vertex_bridge::RawStream raw[16]{};
    raw[0]={reinterpret_cast<const uint8_t*>(stream0),sizeof(stream0),12,true};
    raw[1]={reinterpret_cast<const uint8_t*>(stream1),0,4,false};
    vertex_bridge::PreparedStreams args;
    auto read=[&](auto p,auto n){return r(p,n);};
    assert(vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args)&&args.floats==16&&args.mask==9);
    float expanded[2][8]{};
    fvf::FetchInfo info;
    assert(fvf::expand_vertex_declaration(d,args.streams,0,2,&expanded[0][0],16,info));
    assert(expanded[1][0]==4&&expanded[1][1]==5&&expanded[1][2]==6&&expanded[1][3]==1);
    assert(expanded[1][4]==64/255.0f&&expanded[1][7]==128/255.0f);
    // Cache CPU reale: confronto con l'estrazione originale FVF su due stream,
    // nuova allocazione con byte identici, mutazione e first != 0.
    graphics::VertexDecodeCache vertex_cache(64u<<10,8u<<10);
    graphics::DecodedVertices decoded;std::vector<float> dense;
    assert(graphics::decode_vertices(vertex_cache,d,args,0,2,true,dense,decoded));
    assert(decoded.attributes==9&&dense.size()==16&&!std::memcmp(dense.data(),expanded,sizeof expanded));
    float other[2][3];std::memcpy(other,stream0,sizeof other);
    raw[0].bytes=reinterpret_cast<const uint8_t*>(other);r.a[1].p=raw[0].bytes;
    assert(vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args));
    assert(graphics::decode_vertices(vertex_cache,d,args,0,2,true,dense,decoded));
    assert(vertex_cache.hits==1&&vertex_cache.misses==1);
    other[1][1]=42;
    assert(graphics::decode_vertices(vertex_cache,d,args,0,2,true,dense,decoded)&&dense[9]==42);
    float changed[16]{};
    assert(fvf::expand_vertex_declaration(d,args.streams,0,2,changed,16,info)&&!std::memcmp(dense.data(),changed,sizeof changed));
    assert(vertex_cache.hits==1&&vertex_cache.misses==2);
    raw[0].bytes=reinterpret_cast<const uint8_t*>(stream0);r.a[1].p=raw[0].bytes;
    assert(vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args));
    assert(graphics::decode_vertices(vertex_cache,d,args,0,2,true,dense,decoded)&&!std::memcmp(dense.data(),expanded,sizeof expanded));
    assert(vertex_bridge::prepare_streams(d.layout,raw,1,1,read,args));
    assert(graphics::decode_vertices(vertex_cache,d,args,1,1,true,dense,decoded)&&dense.size()==8&&!std::memcmp(dense.data(),expanded[1],sizeof expanded[1]));
    assert(vertex_cache.hits==2&&vertex_cache.misses==3&&vertex_cache.count==3);
    // Indici native WORD: verifica normalizzazione e invalidazione, callback
    // triangoli semplice del fixture; il caller di produzione usa Expand originale.
    graphics::IndexDecodeCache index_cache(64u<<10,8u<<10);
    graphics::DecodedIndices im;std::vector<uint32_t> list;
    uint16_t ids[]{5,7,9,5,9,11},copyids[6];std::memcpy(copyids,ids,sizeof ids);
    auto triangles=[](uint32_t t,uint32_t n,std::vector<uint32_t>& out,auto index){
        out.resize(n);for(unsigned j=0;j<n;++j)out[j]=index(j);return t;
    };
    assert(graphics::decode_indices(index_cache,ids,6,5,true,list,im,triangles));
    assert(im.low==5&&im.high==11&&im.topology==5&&list==std::vector<uint32_t>({0,2,4,0,4,6}));
    assert(graphics::decode_indices(index_cache,copyids,6,5,true,list,im,triangles)&&index_cache.hits==1);
    copyids[1]=12;
    assert(graphics::decode_indices(index_cache,copyids,6,5,true,list,im,triangles)&&im.high==12&&list[1]==7);
    assert(graphics::decode_indices(index_cache,ids,6,6,true,list,im,triangles)&&im.topology==6);
    assert(index_cache.misses==3&&index_cache.count==3);
    std::printf("NATIVE DECODE CACHE PASS: vertex hits=%llu misses=%llu index hits=%llu misses=%llu bytes=%llu\n",
        (unsigned long long)vertex_cache.hits,(unsigned long long)vertex_cache.misses,
        (unsigned long long)index_cache.hits,(unsigned long long)index_cache.misses,
        (unsigned long long)(vertex_cache.bytes+index_cache.bytes));
    // Capacità dichiarata più corta: non basta che la pagina sia leggibile.
    raw[0].capacity=12;assert(!vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args));
    raw[0].capacity=24;r.a[2].bytes=4;
    assert(!vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args));
    r.a[2].bytes=8;
    assert(vertex_bridge::prepare_streams(d.layout,raw,1,1,read,args)&&args.floats==8);
    raw[1]={};assert(vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args)&&args.mask==1&&args.floats==8);
    raw[0]={};assert(vertex_bridge::prepare_streams(d.layout,raw,0,2,read,args)&&args.mask==0&&args.floats==0);
#ifdef JET2_VERTEX_BRIDGE_NATIVE_READ
    // Static XEX image + guest stack must be recognized by the real
    // NtQueryVirtualMemory/MmQueryAddressProtect-backed system service.
    static const uint32_t image_tokens[]={0x20000000,0x40320000,0xffffffff};
    size_t image_words=0;
    auto real_read=[](auto p,auto n){return !IsBadReadPtr(p,n);};
    assert(real_read(image_tokens,sizeof(image_tokens))&&real_read(stream0,sizeof(stream0)));
    assert(vertex_bridge::declaration_words(image_tokens,real_read,image_words)&&image_words==3);
    fvf::Declaration image_decl;assert(fvf::parse_vertex_declaration(image_tokens,image_words,image_decl));
    raw[0]={reinterpret_cast<const uint8_t*>(stream0),sizeof(stream0),12,true};
    assert(vertex_bridge::prepare_streams(image_decl.layout,raw,0,2,real_read,args)&&args.floats==8);
#endif
    std::puts("NATIVE VERTEX BRIDGE PASS: bounded declaration, resource capacity and DrawUP readable spans");
    return 0;
}
#ifndef JET2_NATIVE_VERTEX_BRIDGE_TEST_NO_MAIN
int main(){return jet2_native_vertex_bridge_regression();}
#endif
