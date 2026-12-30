// Solo fixture sintetiche: parser immagine effetto, byte scratch e DMA.
#include "../../../host/audio_endian.h"
#include "../../../host/dsp56300.h"
#include <array>
#include <cassert>
#include <cstdio>

void HostLog(const char*, ...) {}

static void dma(Dsp56300& d,uint32_t format,bool toScratch,uint32_t mem,uint32_t offset,uint32_t count) {
    constexpr uint32_t node=0x40;
    d.WriteX(node,0x4000); // ultima voce della catena
    d.WriteX(node+1,(15<<5)|(format<<10)|(toScratch?2:0));
    d.WriteX(node+2,count);
    d.WriteX(node+3,mem);
    d.WriteX(node+4,offset);
    d.WriteX(node+5,0);
    d.WriteX(node+6,63);
    d.WriteX(0xffffd4,node);
    d.WriteX(0xffffd6,1);
    assert(d.interrupts&0x80);
}

int run_dsp_endian_test() {
    using namespace soundbytes;
    // Un DWORD negativo come pattern di bit e uno positivo, prodotti in RAM nativa.
    const std::array<uint32_t,2> native{0x12345678,0xfedcba98};
    std::array<uint8_t,10> scratch{};
    assert(native_dwords_to_le(scratch.data()+1,8,native.data(),8));
    assert(scratch[1]==0x78 && scratch[2]==0x56 && scratch[3]==0x34 && scratch[4]==0x12);
    assert(scratch[5]==0x98 && scratch[8]==0xfe);
    assert(load_le<uint32_t>(scratch.data()+1)==native[0]);
    assert(load_le<uint32_t>(scratch.data()+5)==native[1]);
    const auto untouched=scratch;
    assert(!native_dwords_to_le(scratch.data(),7,native.data(),8) && scratch==untouched);
    assert(!native_dwords_to_le(scratch.data(),10,native.data(),3) && scratch==untouched);
    assert(!native_dwords_to_le(scratch.data(),10,nullptr,4) && scratch==untouched);
    assert(low_le64(scratch.data()+1,UINT64_C(0x0123456789abcdef),8));
    assert(scratch[1]==0xef && scratch[8]==0x01 &&
        load_le<uint64_t>(scratch.data()+1)==UINT64_C(0x0123456789abcdef));
    assert(low_le64(scratch.data()+2,UINT64_C(0x0123456789abcdef),1) && scratch[2]==0xef);
    assert(!low_le64(scratch.data(),0,9));

    // Header minimo: due parole di codice, una di stato, un descrittore e una chiave.
    constexpr std::size_t desc=image_code+12;
    std::array<uint8_t,desc+48+1> image{};
    auto* blob=image.data()+1; // intenzionalmente non allineato
    store_le(blob+command_block,uint32_t(2));
    store_le(blob+command_block+4,uint32_t(2));
    store_le(blob+command_block+12,uint32_t(1));
    store_le(blob+desc,uint32_t(1));
    store_le(blob+desc+4,uint32_t(0x1234));
    store_le(blob+desc+8,uint32_t(image_code));
    store_le(blob+desc+12,uint32_t(8));
    store_le(blob+desc+16,uint32_t(image_code+8));
    store_le(blob+desc+20,uint32_t(4));
    EffectFileHeader out{};
    assert(parse_effect_header(blob,image.size()-1,out) && out.count==1 && out.totalScratch==0x1234 &&
        out.command[0]==2 && out.command[1]==2 && out.command[3]==1 &&
        out.maps[0][0]==image_code && out.maps[0][1]==8 && out.maps[0][2]==image_code+8 &&
        out.keysAt==desc+40);
    assert(!parse_effect_header(blob,image.size()-2,out)); // chiave troncata
    store_le(blob+desc+12,uint32_t(9));
    assert(!parse_effect_header(blob,image.size()-1,out)); // codice oltre il blocco
    store_le(blob+desc+12,uint32_t(8));
    store_le(blob+desc,uint32_t(65));
    assert(!parse_effect_header(blob,image.size()-1,out)); // >64
    store_le(blob+desc,uint32_t(1));
    store_le(blob+command_block+4,uint32_t(0xffffffff));
    assert(!parse_effect_header(blob,image.size()-1,out)); // offset enorme senza wrap

    // Dma reale dell'interprete: valori interi sintetici, nessuna musica.
    static Dsp56300 d;
    d.scratch.assign(64,0);
    d.WriteX(0x100,0x123456);
    d.WriteX(0x101,0xfedcba);
    dma(d,2,true,0x100,1,2);
    assert(d.scratch[1]==0x56 && d.scratch[2]==0x34 && d.scratch[3]==0x12 && d.scratch[4]==0);
    assert(d.scratch[5]==0xba && d.scratch[6]==0xdc && d.scratch[7]==0xfe && d.scratch[8]==0);
    dma(d,2,false,0x110,1,2);
    assert(d.ReadX(0x110)==0x123456 && d.ReadX(0x111)==0xfedcba);
    dma(d,1,true,0x100,11,2);
    assert(d.scratch[11]==0x34 && d.scratch[12]==0x12 && d.scratch[13]==0xdc && d.scratch[14]==0xfe);
    dma(d,1,false,0x112,11,2);
    assert(d.ReadX(0x112)==0x123400 && d.ReadX(0x113)==0xfedc00);
    std::puts("PASS: DSP image LE, LFSR byte order, native DWORD boundary, DMA 16/32 bidirectional");
    return 0;
}
#ifndef JET2_INTEGRATED_DSP_TEST
int main() { return run_dsp_endian_test(); }
#endif
