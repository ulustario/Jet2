#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace jet2::xbox360::disc {
// Letture da disco: rispettano l'ordine dei byte anche su PowerPC e non richiedono allineamento.
class View {
    const std::uint8_t* bytes_;
    std::size_t size_;
public:
    View(const void* bytes, std::size_t size) : bytes_(static_cast<const std::uint8_t*>(bytes)), size_(size) {}
    bool fits(std::size_t offset, std::size_t length) const {
        return bytes_ && offset <= size_ && length <= size_ - offset;
    }
    bool u8(std::size_t offset, std::uint8_t& value) const {
        if (!fits(offset, 1)) return false;
        value = bytes_[offset]; return true;
    }
    bool le16(std::size_t offset, std::uint16_t& value) const {
        if (!fits(offset, 2)) return false;
        const auto* p = bytes_ + offset;
        value = std::uint16_t(p[0]) | (std::uint16_t(p[1]) << 8); return true;
    }
    bool le32(std::size_t offset, std::uint32_t& value) const {
        if (!fits(offset, 4)) return false;
        const auto* p = bytes_ + offset;
        value = std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24); return true;
    }
    bool f32(std::size_t offset, float& value) const {
        static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559, "Serve IEEE754 binary32");
        std::uint32_t bits = 0;
        if (!le32(offset, bits)) return false;
        std::memcpy(&value, &bits, sizeof(value)); return true;
    }
    bool array(std::size_t offset, std::size_t count, std::size_t stride) const {
        return stride != 0 && count <= std::numeric_limits<std::size_t>::max() / stride && fits(offset, count * stride);
    }
};
// Layout dei campi già documentato da Jet2 in src/JSRF/Files/WideFiles.hpp.
struct MotionHeader {
    std::uint8_t channels, bones;
    std::uint16_t frames;
    std::uint32_t keys;
};
inline bool motion_header(View v, MotionHeader& result) {
    MotionHeader x{};
    if (!v.u8(0, x.channels) || !v.u8(1, x.bones) || !v.le16(2, x.frames) || !v.le32(4, x.keys)) return false;
    if (x.bones && (!x.keys || !v.array(x.keys, x.bones, 16))) return false;
    result=x; return true;
}
struct CameraHeader {
    std::uint32_t path, frames;
    std::uint16_t version, reserved;
};
inline bool camera_header(View v, CameraHeader& result) {
    CameraHeader x{};
    if (!v.le32(0, x.path) || !v.le32(4, x.frames) || !v.le16(8, x.version) || !v.le16(10, x.reserved)) return false;
    if (x.version != 0x1C1 || !x.path || !v.fits(x.path, 0x20)) return false;
    result=x; return true;
}
struct TextureHeader {
    std::uint32_t key, flags, levels;
    std::uint16_t width, height;
};
inline bool texture_header(View v, TextureHeader& result) {
    TextureHeader x{};
    if (!v.fits(0, 0x20) || !v.le32(0, x.key) || !v.le16(0x14, x.width) || !v.le16(0x16, x.height) || !v.le32(0x18, x.flags) || !v.le32(0x1C, x.levels)) return false;
    result=x; return true;
}
} // namespace jet2::xbox360::disc
