#pragma once
#include <cstddef>
#include <cstdint>

namespace jet2::xbox360::graphics {
// PSB0 è sempre una serializzazione Xbox LE, anche nei BYTE statici.
// Il destinatario D3D usa invece parole numeriche native, non il file raw.
constexpr std::size_t pixel_shader_words=60;
constexpr std::size_t pixel_shader_blob_bytes=4+pixel_shader_words*4;
inline bool decode_pixel_shader_blob(const void* data,std::size_t size,
                                     std::uint32_t (&words)[pixel_shader_words]) noexcept {
    if(!data||size<pixel_shader_blob_bytes)return false;
    const auto* p=static_cast<const std::uint8_t*>(data);
    if(p[0]!='P'||p[1]!='S'||p[2]!='B'||p[3]!='0')return false;
    for(std::size_t i=0;i<pixel_shader_words;++i) {
        const auto* v=p+4+i*4;
        words[i]=std::uint32_t(v[0])|(std::uint32_t(v[1])<<8)|
            (std::uint32_t(v[2])<<16)|(std::uint32_t(v[3])<<24);
    }
    return true;
}
}
