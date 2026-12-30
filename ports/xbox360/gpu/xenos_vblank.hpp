// Attesa bounded su un contatore vblank reale fornito dal chiamante.
// Non crea eventi sintetici: il mock del test verifica solo la macchina wait.
#pragma once
#include <cstdint>
namespace jet2::xbox360::graphics {
template<class Counters,class Poll,class Pause,class Clock>
constexpr bool wait_real_vblank(std::uint32_t previous,std::uint32_t timeout_ms,Counters& out,
                                Poll poll,Pause pause,Clock clock) {
    out={};
    if(timeout_ms>1000)return false; // mai blocco indefinito
    std::uint64_t began=0;
    if(!clock(began))return false;
    for(std::uint32_t attempt=0;;++attempt) {
        if(!poll(out))return false;
        if(out.vblanks!=previous)return true; // include wrap uint32
        std::uint64_t now=0;
        if(!clock(now)||now<began||now-began>=timeout_ms||attempt>=timeout_ms)return false;
        if(!pause())return false;
    }
}
}
