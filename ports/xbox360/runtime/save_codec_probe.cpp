#include "../../../src/JSRF/Files/Xbox360SaveCodec.hpp"
#include <cstdio>
namespace {
unsigned fnv(const std::uint8_t* in,std::size_t n) {
    unsigned hash=2166136261u;
    for(std::size_t i=0;i<n;i++)hash=(hash^in[i])*16777619u;
    return hash;
}
int check(){
    using namespace jet2::xbox360::save;
    static std::array<std::uint8_t,sd_bytes> little{},big{},decoded{};
    for(std::size_t i=0;i<little.size();i++)little[i]=static_cast<std::uint8_t>(i*37+11);
    if(!convert_sd(little.data(),big.data(),sd_bytes,Order::Little,Order::Big))return 1;
    if(big[0]!=little[3]||big[3]!=little[0]||
       big[scores_start]!=little[scores_start+3]||big[scores_start+4]!=little[scores_start+4]||
       big[scores_end]!=little[scores_end+3])return 2;
    Key key;key.lane={2,5,0,7,3,1,6,4};key.bit={7,0,2,5,1,6,3,4};
    for(unsigned i=0;i<32;i++)key.rotate[i]=static_cast<std::uint8_t>(i*19+3);
    static std::array<std::uint8_t,slot_bytes> canonical{},canonical_big{};
    if(!encode_slot(little.data(),Order::Little,key,canonical.data(),slot_bytes)||
       !encode_slot(big.data(),Order::Big,key,canonical_big.data(),slot_bytes)||
       canonical!=canonical_big)return 3;
    // Golden generato con algoritmo di riferimento indipendente dal codec.
    if(fnv(canonical.data(),slot_bytes)!=0xa7b5122f)return 4;
    constexpr std::uint32_t lane_checks[]={7636,5939,7635,7635,5941,4242,5941,9334};
    for(unsigned i=0;i<8;i++)if(read32(canonical.data()+4*i,Order::Little)!=lane_checks[i])return 5;
    if(!decode_slot(canonical.data(),slot_bytes,decoded.data(),Order::Big)||decoded!=big)return 6;
    static std::array<std::uint8_t,slot_bytes> bad{};bad=canonical;bad[64]=8;decoded.fill(0x5a);
    if(decode_slot(bad.data(),slot_bytes,decoded.data(),Order::Big)||decoded[0]!=0x5a)return 7;
    bad=canonical;bad[72]=bad[73];
    if(decode_slot(bad.data(),slot_bytes,decoded.data(),Order::Big))return 8;
    bad=canonical;bad[key_bytes]^=1;
    if(decode_slot(bad.data(),slot_bytes,decoded.data(),Order::Big)||
       decode_slot(canonical.data(),slot_bytes-1,decoded.data(),Order::Big))return 9;
    // Contenitore 3 slot: header in ordine nativo, stream slot canonico.
    write32(little.data(),5,Order::Little);
    if(!encode_slot(little.data(),Order::Little,key,canonical.data(),slot_bytes))return 10;
    static std::array<std::uint8_t,file_bytes> file{};file.fill(0);
    std::memcpy(file.data(),"JSRF",4);
    write32(file.data()+0x1c,1,Order::Big);write32(file.data()+0x20,5,Order::Big);
    write32(file.data()+0x24,0x1234,Order::Big);
    std::memcpy(file.data()+header_bytes,canonical.data(),slot_bytes);
    if(!convert_file_header(file.data(),file_bytes,Order::Big,Order::Little)||!valid_disk_payload(file.data(),file_bytes))return 11;
    if(file[0x1c]!=1||file[0x20]!=5||file[0x24]!=0x34||file[0x25]!=0x12||
       std::memcmp(file.data()+header_bytes,canonical.data(),slot_bytes))return 12;
    file[0x1c]=2;if(valid_disk_payload(file.data(),file_bytes))return 13;
    file[0x1c]=1;file[header_bytes+key_bytes]^=1;
    if(valid_disk_payload(file.data(),file_bytes))return 14;
    return 0;
}
}
int run_save_codec_probe(){
    const int result=check();
    if(result)std::printf("XENON_SAVECODEC FAIL %d\n",result);
    else std::puts("XENON_SAVECODEC PASS: canonical 0x3508 payload, 0x3560 slot, 0xA06C file, LE golden and malformed rejection");
    return result;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_save_codec_probe();}
#endif
