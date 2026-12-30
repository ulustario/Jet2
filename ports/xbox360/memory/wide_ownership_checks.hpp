#pragma once
#include "../../../host/xbox360/wide_ownership.hpp"
#include <vector>
#include <cstdint>
#include <algorithm>
namespace jet2::xbox360::test {
inline int ownership_check() {
    WideOwnership registry;
    // Indirizzi sintetici: non dereferenziare mai, test del registro numerico.
    auto p=[](std::uintptr_t v){return reinterpret_cast<void*>(v);};
    for(unsigned i=0;i<137;i++) {
        if(!registry.own(p(0x10000+i),p(0x20000+i*32),16))return 1;
    }
    if(!registry.own(p(0x10000),p(0x20000),16)||registry.count()!=137)return 2;
    if(registry.own(p(0x10000),p(0x20000),15)||registry.own(p(0x10001),p(0x20000),16))return 3;
    if(registry.own(nullptr,p(0x45678),16)||registry.own(p(0x45679),p(0x45678),16))return 4;
    if(!registry.own(p(0x20001),p(0x70000),8)||!registry.own(p(0x70003),p(0x71000),0))return 5;
    std::vector<void*> freed;
    auto destroy=[&](void* v) {
        freed.push_back(v);
        if(v==p(0x71000)) { // callback sbloccata e release annidato, su altro owner
            auto noop=[&](void* x){freed.push_back(x);};
            registry.release(p(0x40000),16,noop);
        }
    };
    if(!registry.own(p(0x40001),p(0x80000),16))return 6;
    registry.release(p(0x10000),137,destroy);
    if(registry.count()!=0||freed.size()!=140)return 7;
    const auto at=[&](void* q){return std::find(freed.begin(),freed.end(),q);};
    if(!(at(p(0x71000))<at(p(0x70000))&&at(p(0x70000))<at(p(0x20000))))return 8;
    registry.release(p(0x10000),137,destroy);
    if(freed.size()!=140)return 9;
    if(!registry.own(p(UINTPTR_MAX),p(0x90000),8))return 10;
    registry.release(p(UINTPTR_MAX-3),4,destroy);
    if(freed.back()!=p(0x90000)||registry.count()!=0)return 11;
    return 0;
}
}
