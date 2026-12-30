#include "game_heap_checks.hpp"
namespace { bool running=false; }
void game_heap_probe_on_free(void* p,std::size_t n) {
    if(running) jet2::xbox360::test::on_free(p,n);
}
#ifndef JET2_INTEGRATED_PROBE
void WideBlockFreed(void* p,std::size_t n){game_heap_probe_on_free(p,n);}
#endif
int run_game_heap_probe(){
    running=true;
    const int result=jet2::xbox360::test::check_heap();
    running=false;
    if(result) std::printf("XENON_GAMEHEAP FAIL %d\n",result);
    else std::puts("XENON_GAMEHEAP PASS: explicit ownership, zeroing, alignment, reentrant free, tail guard");
    return result;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_game_heap_probe();}
#endif
