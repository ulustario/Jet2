#include "wide_ownership_checks.hpp"
#include "../../../host/xbox360/whole_file.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <thread>
#include <atomic>

void WideOwn(const void*,void*);
void WideOwnSized(const void*,void*,size_t);
void WideBlockFreed(void*,size_t);
namespace {
void* file_block{};
DWORD file_bytes{};
bool read_failure=false;
bool short_read=false;
std::vector<void*> freed;
}
extern "C" void* KernelVirtualAlloc(void*,SIZE_T bytes,DWORD type,DWORD protect) {
    assert(!file_block && type==(MEM_RESERVE|MEM_COMMIT) && protect==PAGE_READWRITE);
    file_block=std::calloc(1,bytes);file_bytes=bytes;return file_block;
}
extern "C" BOOL KernelVirtualFree(void* block,SIZE_T length,DWORD type) {
    assert(block==file_block&&!length&&type==MEM_RELEASE);
    WideBlockFreed(block,file_bytes);
    std::free(block);file_block=nullptr;return TRUE;
}
extern "C" BOOL KernelReadFile(HANDLE,void* out,DWORD bytes,DWORD* done,OVERLAPPED*) {
    if(read_failure)return FALSE;
    std::memset(out,0x52,bytes);
    *done=short_read?bytes-1:bytes;return TRUE;
}
extern "C" void HostMissionBuiltFreed(void* built){freed.push_back(built);}
int main(){
    using namespace jet2::xbox360;
    assert(!test::ownership_check());
    // Actual wrappers: native owned source from ReadWholeOwned (virtual kernel mock),
    // actual operator new for derived records and nested derived-owned native buffer.
    auto* whole=static_cast<unsigned char*>(ReadWholeOwned(nullptr,128));
    assert(whole&&whole[127]==0x52);
    auto* parent=static_cast<unsigned char*>(::operator new(32));
    auto* leaf=::operator new(12);
    auto* other=::operator new(4);
    WideOwnSized(whole+3,parent,32);
    WideOwn(parent+6,leaf);
    WideOwn(whole+16,other);
    WideOwn(parent+6,leaf); // idempotent same source, same built
    ReleaseWholeOwned(whole);
    assert(!file_block && freed.size()==3 && freed[0]==leaf && freed[1]==parent && freed[2]==other);
    // read failure/partial data: release matching VM block, not malloc/free.
    read_failure=true;
    assert(!ReadWholeOwned(nullptr,33)&&!file_block);
    read_failure=false;short_read=true;
    assert(!ReadWholeOwned(nullptr,33)&&!file_block);
    assert(!ReadWholeOwned(nullptr,0)&&!ReadWholeOwned(nullptr,INVALID_FILE_SIZE));
    // Registry concurrent distinct sources and destruction, no unsynchronized volatile bounds.
    WideOwnership concurrent;
    std::atomic<unsigned> released{0};
    std::vector<std::thread> threads;
    for(unsigned j=0;j<4;j++)threads.emplace_back([&,j]{
        const auto start=std::uintptr_t(0x100000+j*4096);
        for(unsigned n=0;n<128;n++)assert(concurrent.own(reinterpret_cast<void*>(start+n),reinterpret_cast<void*>(start+1024+n),0));
        auto destroy=[&](void*){++released;};
        concurrent.release(reinterpret_cast<void*>(start),128,destroy);
    });
    for(auto& thread:threads)thread.join();
    assert(released==512&&!concurrent.count());
    std::puts("PASS: actual WideOwn/WideOwnSized/BlockFreed, explicit whole file, nested release, 512 concurrent registrations");
}
