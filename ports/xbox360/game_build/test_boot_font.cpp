#include "native_boot_font.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>
struct Glyph { float u,v,width; std::uint32_t unused_0x0C; };
static std::vector<std::uint8_t> read(const char* f) {
    std::ifstream in(f,std::ios::binary);
    return {std::istreambuf_iterator<char>(in),{}};
}
int main(int argc,char** argv) {
    if(argc!=4) return 1;
    auto valid=read(argv[1]);auto shortfile=read(argv[2]);auto invalid=read(argv[3]);
    std::array<Glyph,96> glyphs{};
    using jet2::xbox360::decode_boot_font_metrics;
    if(!decode_boot_font_metrics(glyphs.data(),valid.data(),valid.size())) return 2;
    if(glyphs[13].u!=10.0f/127 || glyphs[13].v!=16.0f/127 ||
        glyphs[13].width!=7 || glyphs[13].unused_0x0C!=0xB007000D) return 3;
    if(decode_boot_font_metrics(glyphs.data(),shortfile.data(),shortfile.size())) return 4;
    if(decode_boot_font_metrics(glyphs.data(),invalid.data(),invalid.size())) return 5;
    if(glyphs[13].unused_0x0C!=0xB007000D) return 6;
    std::puts("JET2_BOOT_FONT PASS: LE metrics, fixed atlas size, transactional rejection");
}
