// Pointer-only D3D ABI: prova il bridge con range reali di dati sintetici.
// Il callback di test conosce esattamente i limiti delle tre allocazioni.
#include "../../../host/xbox360/native_vertex_bridge.hpp"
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
