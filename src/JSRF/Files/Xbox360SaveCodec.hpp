#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

namespace jet2::xbox360::save {
enum class Order { Little, Big };
inline Order native_order() {
    const std::uint16_t word=1;
    return *reinterpret_cast<const unsigned char*>(&word)?Order::Little:Order::Big;
}
inline std::uint32_t read32(const std::uint8_t* p,Order order) {
    std::uint32_t value=0;
    for(unsigned i=0;i<4;i++)value|=std::uint32_t(p[i])<<((order==Order::Little?i:3-i)*8);
    return value;
}
inline void write32(std::uint8_t* p,std::uint32_t value,Order order) {
    for(unsigned i=0;i<4;i++)p[i]=static_cast<std::uint8_t>(value>>((order==Order::Little?i:3-i)*8));
}
// sdData: parole 32 bit fino a HighScores, 320 record (DWORD, 4 BYTE),
// poi nuovamente DWORD fino alla fine; float IEEE-754 sono bit pattern DWORD.
constexpr std::size_t sd_bytes=0x3508, scores_start=0x2a98, scores_count=16*4*5,
    score_bytes=8, scores_end=scores_start+scores_count*score_bytes;
constexpr std::size_t key_bytes=0x50, plain_bytes=sd_bytes+8, slot_bytes=key_bytes+plain_bytes,
    header_bytes=0x4c, file_bytes=header_bytes+3*slot_bytes;
static_assert(scores_end==0x3498&&slot_bytes==0x3560&&file_bytes==0xa06c);
inline void convert_words(const std::uint8_t* source,std::uint8_t* dest,std::size_t n,Order from,Order to) {
    for(std::size_t at=0;at<n;at+=4)write32(dest+at,read32(source+at,from),to);
}
inline bool convert_sd(const void* source,void* dest,std::size_t n,Order from,Order to) {
    if(!source||!dest||n!=sd_bytes)return false;
    auto* a=static_cast<const std::uint8_t*>(source);
    auto* b=static_cast<std::uint8_t*>(dest);
    convert_words(a,b,scores_start,from,to);
    for(std::size_t at=scores_start;at<scores_end;at+=score_bytes){
        write32(b+at,read32(a+at,from),to);
        std::memmove(b+at+4,a+at+4,4);
    }
    convert_words(a+scores_end,b+scores_end,sd_bytes-scores_end,from,to);
    return true;
}
struct Key {
    std::array<std::uint8_t,32> rotate{};
    std::array<std::uint8_t,8> lane{},bit{};
};
inline bool permutation(const std::array<std::uint8_t,8>& value) {
    unsigned used=0;
    for(auto v:value){if(v>=8||(used&(1u<<v)))return false;used|=1u<<v;}
    return used==255;
}
inline std::uint8_t rotl(std::uint8_t x,unsigned n) {
    n&=7;return static_cast<std::uint8_t>((unsigned(x)<<n)|(unsigned(x)>>(8-n)));
}
inline std::uint8_t rotr(std::uint8_t x,unsigned n){return rotl(x,8-(n&7));}
inline unsigned popcount(std::uint8_t x) {
    unsigned n=0;for(unsigned i=0;i<8;i++)n+=(x>>i)&1;return n;
}
inline int signed_rotate(std::uint8_t x){return x<128?int(x):int(x)-256;}
inline unsigned rotate_amount(int x){return unsigned(x<0?-x:x)&7;}
inline bool encode_slot(const void* source,Order order,const Key& key,void* output,std::size_t size) {
    if(!source||!output||size!=slot_bytes||!permutation(key.lane)||!permutation(key.bit))return false;
    std::unique_ptr<std::uint8_t[]> plain(new(std::nothrow) std::uint8_t[plain_bytes]{}); // trailer zero
    if(!plain||!convert_sd(source,plain.get(),sd_bytes,order,Order::Little))return false;
    auto* out=static_cast<std::uint8_t*>(output);
    std::array<std::uint32_t,8> checksum{};
    for(std::size_t i=0;i<plain_bytes;i++) {
        const auto lane=i&7, at=(i&~std::size_t{7})+key.lane[lane];
        const auto byte=plain[at];
        unsigned permuted=0;
        for(unsigned k=0;k<8;k++)permuted|=((byte>>k)&1u)<<key.bit[k];
        const int rotation=signed_rotate(key.rotate[at&31]);
        auto rotated=rotation<0?rotr(static_cast<std::uint8_t>(permuted),rotate_amount(rotation)):
                                rotl(static_cast<std::uint8_t>(permuted),rotate_amount(rotation));
        out[key_bytes+i]=rotated;checksum[lane]+=popcount(rotated);
    }
    for(unsigned i=0;i<8;i++)write32(out+4*i,checksum[i],Order::Little);
    std::memcpy(out+32,key.rotate.data(),32);
    std::memcpy(out+64,key.lane.data(),8);
    std::memcpy(out+72,key.bit.data(),8);
    return true;
}
inline bool decode_slot(const void* input,std::size_t size,void* native,Order order) {
    if(!input||!native||size!=slot_bytes)return false;
    const auto* in=static_cast<const std::uint8_t*>(input);
    Key key;
    std::memcpy(key.rotate.data(),in+32,32);std::memcpy(key.lane.data(),in+64,8);std::memcpy(key.bit.data(),in+72,8);
    // Non usare lane/bit da file prima di validare le permutazioni.
    if(!permutation(key.lane)||!permutation(key.bit))return false;
    std::unique_ptr<std::uint8_t[]> plain(new(std::nothrow) std::uint8_t[plain_bytes]);
    if(!plain)return false;
    std::array<std::uint32_t,8> checksum{};
    for(std::size_t i=0;i<plain_bytes;i++){
        const auto lane=i&7,at=(i&~std::size_t{7})+key.lane[lane];
        auto byte=in[key_bytes+i];checksum[lane]+=popcount(byte);
        const int rotation=signed_rotate(key.rotate[at&31]);
        byte=rotation<0?rotl(byte,rotate_amount(rotation)):rotr(byte,rotate_amount(rotation));
        unsigned decoded=0;
        for(unsigned k=0;k<8;k++)decoded|=((byte>>key.bit[k])&1u)<<k;
        plain[at]=static_cast<std::uint8_t>(decoded);
    }
    for(unsigned i=0;i<8;i++)if(checksum[i]!=read32(in+4*i,Order::Little))return false;
    // I vecchi save possono avere gli 8 byte riservati non zero: ignorarli.
    return convert_sd(plain.get(),native,sd_bytes,Order::Little,order);
}
inline bool valid_header(const std::uint8_t* p,std::size_t size,Order order) {
    if(!p||size!=file_bytes||std::memcmp(p,"JSRF",4))return false;
    // SaveSlot: used, chapter, playtime, unused, quattro DWORD native.
    for(unsigned i=0;i<3;i++){
        const auto* slot=p+0x1c+i*16;
        const auto used=read32(slot,order);
        if(used>1||(used&&read32(slot+4,order)>10))return false;
    }
    return true;
}
inline bool convert_file_header(void* file,std::size_t size,Order from,Order to) {
    auto* p=static_cast<std::uint8_t*>(file);
    if(!valid_header(p,size,from))return false;
    // Magic e slot codificati restano byte stream; solo header DWORD cambia ordine.
    convert_words(p+4,p+4,header_bytes-4,from,to);
    return true;
}
inline bool valid_disk_payload(const void* file,std::size_t size) {
    const auto* p=static_cast<const std::uint8_t*>(file);
    if(!valid_header(p,size,Order::Little))return false;
    std::unique_ptr<std::uint8_t[]> plain(new(std::nothrow) std::uint8_t[sd_bytes]);
    if(!plain)return false;
    for(unsigned i=0;i<3;i++)if(read32(p+0x1c+i*16,Order::Little)){
        if(!decode_slot(p+header_bytes+i*slot_bytes,slot_bytes,plain.get(),Order::Little)||
           read32(plain.get(),Order::Little)>10)return false;
    }
    return true;
}
}
