#include "../../../src/JSRF/Files/Xbox360TagPixels.hpp"
#include <cassert>
#include <vector>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    std::vector<std::uint8_t> disk(18+24+1),surface(1024*1024*4,0xCC);
    auto input=disk.data()+1;
    for(unsigned i=0;i<24;++i)input[18+i]=static_cast<std::uint8_t>(i+1);
    assert(tag_picture_copy(input,42,surface.data(),surface.size(),3,2,10,20));
    assert(std::memcmp(surface.data()+(20*1024+10)*4,input+30,12)==0);
    assert(std::memcmp(surface.data()+(21*1024+10)*4,input+18,12)==0);
    auto before=surface;
    assert(!tag_picture_copy(input,41,surface.data(),surface.size(),3,2,10,20)&&surface==before);
    assert(!tag_picture_copy(input,42,surface.data(),surface.size(),3,2,1022,20)&&surface==before);
    std::vector<std::uint8_t> atlas(tag_atlas_bytes,0xFF);
    for(unsigned kind=0;kind<5;++kind)for(unsigned gang=0;gang<4;++gang){
        TagAtlasRect r{};assert(tag_atlas_rect(kind,gang,r));
        std::vector<std::uint8_t> raw(std::size_t(r.w)*r.h*4+1);
        auto pixels=raw.data()+1;
        for(size_t i=0;i<raw.size()-1;++i)pixels[i]=static_cast<std::uint8_t>((i+kind*17+gang*13)%251);
        assert(tag_atlas_copy(kind,gang,pixels,raw.size()-1,atlas.data(),atlas.size()));
        for(unsigned row=0;row<r.h;++row)
            assert(!memcmp(atlas.data()+(std::size_t(r.y+row)*1024+r.x)*4,pixels+std::size_t(row)*r.w*4,r.w*4));
        auto snapshot=atlas;
        assert(!tag_atlas_copy(kind,gang,pixels,raw.size()-2,atlas.data(),atlas.size())&&snapshot==atlas);
    }
    TagAtlasRect r{};assert(!tag_atlas_rect(5,0,r)&&!tag_atlas_rect(0,4,r));
    CustomTagLayout l{};assert(custom_tag_layout(4,0x37C+0x2000+0x100000+0x80000+0x40000,l));
    assert(l.pixelAt==156+0x2000+0x100000+0x80000&&l.pixelBytes==0x40000);
    assert(!custom_tag_layout(5,l.total,l)&&!custom_tag_layout(4,l.total-1,l));
    std::puts("JET2_TAG_PIXELS PASS: bottom-up GRF and raw BC3 atlas bounds");
    return 0;
}
