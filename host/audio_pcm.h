// Provenienza PCM16 esplicita: byte del disco LE o valori Sint16 prodotti in RAM.
#pragma once
#include "audio_endian.h"

namespace soundbytes {
enum class Pcm16Order { DiscLittle, Native };

inline int pcm16(const void* bytes,Pcm16Order order) {
    if (order==Pcm16Order::Native) {
        int16_t sample;
        std::memcpy(&sample,bytes,sizeof sample);
        return sample;
    }
    const auto sample=load_le<uint16_t>(bytes);
    // Estensione del segno senza cast dipendente dall'implementazione.
    return sample>=0x8000 ? int(sample)-65536 : int(sample);
}

inline float pcm16_unit(const void* bytes,Pcm16Order order) {
    return pcm16(bytes,order)*(1.0f/32768.0f);
}
} // namespace soundbytes
