#include "../../../host/xbox360/game_heap.hpp"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdio>
extern "C" void* GlobalAlloc(unsigned,size_t);
extern "C" void* RtlAllocateHeap(void*,unsigned,size_t);
extern "C" void* HeapAlloc(void*,unsigned,size_t);
extern "C" void* LocalFree(void*);
extern "C" int HeapFree(void*,unsigned,void*);
extern "C" unsigned char RtlFreeHeap(void*,unsigned,void*);
void WideBlockFreed(void*,size_t){}
int main(){
    auto* a=static_cast<unsigned char*>(GlobalAlloc(0x40,153));
    auto* b=RtlAllocateHeap(nullptr,8,31);
    auto* c=HeapAlloc(nullptr,0,13);
    size_t bytes=0;
    using jet2::xbox360::GameHeapSize;
    assert(a&&GameHeapSize(a,bytes)&&bytes==153);
    for(size_t n=0;n<bytes;n++)assert(a[n]==0);
    assert(b&&GameHeapSize(b,bytes)&&bytes==31);
    assert(c&&GameHeapSize(c,bytes)&&bytes==13);
    assert(!LocalFree(a)&&RtlFreeHeap(nullptr,0,b)&&HeapFree(nullptr,0,c));
    auto* foreign=std::malloc(13);
    assert(LocalFree(foreign)==foreign);
    std::free(foreign);
    assert(!GlobalAlloc(0,0x80000000));
    std::puts("PASS: actual XAPI Global/Rtl/HeapAlloc SIZE_T bridge, zero and free provenance");
}
