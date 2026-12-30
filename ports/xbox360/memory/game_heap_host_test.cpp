#include "game_heap_checks.hpp"
#include <thread>
#include <atomic>
#include <cassert>
#include <vector>
static std::atomic<bool> multithread{false};
static std::atomic<unsigned> frees{0};
void WideBlockFreed(void* p,std::size_t n){
    if(!multithread.load())jet2::xbox360::test::on_free(p,n);
    else ++frees;
}
int main(){
    assert(!jet2::xbox360::test::check_heap());
    multithread=true;
    std::vector<std::thread> threads;
    for(unsigned i=0;i<8;i++)threads.emplace_back([]{
        for(std::size_t n=1;n<513;n++){
            auto* p=jet2::xbox360::GameHeapAllocate(n);
            std::size_t size=0;
            assert(p&&jet2::xbox360::GameHeapSize(p,size)&&size==n);
            std::memset(p,0x42,n);
            assert(jet2::xbox360::GameHeapRelease(p));
        }
    });
    for(auto& thread:threads)thread.join();
    assert(frees==4096);
    HostHeapCheck([](const char* line){
        assert(std::strstr(line,"0 blocks, 0 bytes") && std::strstr(line,"1 released tail errors"));
    });
    std::puts("PASS: explicit game heap, separate CRT ownership, reentrancy, corruption record, 4096 concurrent allocations");
}
