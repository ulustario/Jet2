#include "xenos_vblank.hpp"
using namespace jet2::xbox360::graphics;
struct Counter {std::uint32_t vblanks=0;};
constexpr bool test_wait() {
    Counter out{};
    unsigned ticks=0,pauses=0;
    auto poll=[&](Counter& c){c.vblanks=ticks;return true;};
    auto pause=[&](){++pauses;++ticks;return true;};
    auto clock=[&](std::uint64_t& now){now=ticks;return true;};
    if(!wait_real_vblank(0,100,out,poll,pause,clock)||out.vblanks!=1||pauses!=1)return false;
    // Un contatore già avanzato non dorme.
    if(!wait_real_vblank(0,0,out,poll,pause,clock)||pauses!=1)return false;
    auto frozen=[&](Counter& c){c.vblanks=42;return true;};
    if(wait_real_vblank(42,3,out,frozen,pause,clock)||pauses!=4)return false;
    // Clock congelato: limite iterazioni rende il wait comunque bounded.
    auto static_clock=[](std::uint64_t& now){now=0;return true;};
    if(wait_real_vblank(42,3,out,frozen,pause,static_clock)||pauses!=7)return false;
    if(wait_real_vblank(42,1001,out,frozen,pause,clock))return false;
    auto failed=[](Counter&){return false;};
    if(wait_real_vblank(0,10,out,failed,pause,clock))return false;
    // Cambio a zero al wrap viene riconosciuto senza test signed.
    auto zero=[](Counter& c){c.vblanks=0;return true;};
    return wait_real_vblank(UINT32_MAX,10,out,zero,pause,clock)&&out.vblanks==0;
}
static_assert(test_wait(),"vblank wait");
int main(){return test_wait()?0:1;}
