#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace jet2::xbox360::disc {
enum class Order { Little, Big };
template<class T>
using Unsigned = std::make_unsigned_t<T>;

template<class T> constexpr void require_integer() {
    static_assert(std::is_integral_v<T> && !std::is_same_v<T,bool>);
    static_assert(sizeof(T)==1 || sizeof(T)==2 || sizeof(T)==4 || sizeof(T)==8);
    static_assert(!std::is_signed_v<T> ||
        (std::numeric_limits<T>::min)() == -(std::numeric_limits<T>::max)()-1,
        "Serve rappresentazione signed in complemento a due");
}

// Letture da disco: rispettano l'ordine dei byte anche su PowerPC e non richiedono allineamento.
class View {
    const std::uint8_t* bytes_;
    std::size_t size_;
public:
    View(const void* bytes, std::size_t size) : bytes_(static_cast<const std::uint8_t*>(bytes)), size_(size) {}
    bool fits(std::size_t offset, std::size_t length) const {
        return bytes_ && offset <= size_ && length <= size_ - offset;
    }
    template<class T>
    bool integer(std::size_t offset, Order order, T& value) const {
        require_integer<T>();
        if (!fits(offset, sizeof(T))) return false;
        Unsigned<T> bits=0;
        for (std::size_t i=0; i<sizeof(T); ++i) {
            const auto idx=order==Order::Big ? i : sizeof(T)-1-i;
            bits=static_cast<Unsigned<T>>((bits << 8) | bytes_[offset+idx]);
        }
        // Copia il pattern nativo, senza cast signed fuori range e senza accessi disallineati.
        std::memcpy(&value,&bits,sizeof(T)); return true;
    }
    bool u8(std::size_t offset, std::uint8_t& value) const {
        return integer(offset, Order::Little, value);
    }
    bool le16(std::size_t offset, std::uint16_t& value) const {
        return integer(offset, Order::Little, value);
    }
    bool le32(std::size_t offset, std::uint32_t& value) const {
        return integer(offset, Order::Little, value);
    }
    bool le64(std::size_t offset, std::uint64_t& value) const {
        return integer(offset, Order::Little, value);
    }
    bool be16(std::size_t offset, std::uint16_t& value) const {
        return integer(offset, Order::Big, value);
    }
    bool be32(std::size_t offset, std::uint32_t& value) const {
        return integer(offset, Order::Big, value);
    }
    bool be64(std::size_t offset, std::uint64_t& value) const {
        return integer(offset, Order::Big, value);
    }
    template<class T> bool floating(std::size_t offset, Order order, T& value) const {
        static_assert(std::is_same_v<T,float> || std::is_same_v<T,double>);
        static_assert(std::numeric_limits<T>::is_iec559 && (sizeof(T)==4 || sizeof(T)==8));
        using Bits=std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
        Bits bits{};
        if (!integer(offset,order,bits)) return false;
        std::memcpy(&value,&bits,sizeof(value)); return true;
    }
    bool f32(std::size_t offset, float& value) const {
        return floating(offset,Order::Little,value);
    }
    bool array(std::size_t offset, std::size_t count, std::size_t stride) const {
        return stride != 0 && count <= (std::numeric_limits<std::size_t>::max)() / stride && fits(offset, count * stride);
    }
};
// Scritture solo in un buffer di destinazione esplicito, non nei dati originali.
class Writer {
    std::uint8_t* bytes_;
    std::size_t size_;
public:
    Writer(void* bytes, std::size_t size):bytes_(static_cast<std::uint8_t*>(bytes)),size_(size) {}
    template<class T> bool integer(std::size_t offset, Order order, T value) {
        require_integer<T>();
        if (!View(bytes_,size_).fits(offset,sizeof(T))) return false;
        Unsigned<T> bits{};
        std::memcpy(&bits,&value,sizeof(T));
        for(std::size_t i=0; i<sizeof(T); ++i) {
            const auto idx=order==Order::Little ? i : sizeof(T)-1-i;
            bytes_[offset+idx]=static_cast<std::uint8_t>(bits & 0xFF);
            bits=static_cast<Unsigned<T>>(bits >> 8);
        }
        return true;
    }
    template<class T> bool floating(std::size_t offset, Order order, T value) {
        static_assert(std::is_same_v<T,float> || std::is_same_v<T,double>);
        static_assert(std::numeric_limits<T>::is_iec559 && (sizeof(T)==4 || sizeof(T)==8));
        using Bits=std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
        Bits bits{};
        std::memcpy(&bits,&value,sizeof(T));
        return integer(offset,order,bits);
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
