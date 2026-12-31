// Controllo host dei dati artificiali tramite i parser realmente usati da WideFiles.
#include "JSRF/Files/Xbox360MissionBin.hpp"
#include "JSRF/Files/Xbox360MissionDat.hpp"
#include "JSRF/Files/Xbox360Mark.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace jet2::xbox360::disc;
using Bytes=std::vector<uint8_t>;
static Bytes read(const std::string& path){std::ifstream f(path,std::ios::binary);assert(f);return Bytes(std::istreambuf_iterator<char>(f),{});}
static uint32_t word(const Bytes& data,size_t at){uint32_t x=0;assert(at+4<=data.size());std::memcpy(&x,data.data()+at,4);return x;}
int main(int argc,char** argv){
    assert(argc==2);const std::string root=argv[1];auto file=[&](const char* path){return read(root+"/"+path);};
    auto bin=file("Media/Mission/mssn0101.bin");MissionBinPlan plan;
    assert(mission_bin_plan(bin.data(),bin.size(),plan));Bytes native(bin.size());
    assert(normalize_mission_bin(bin.data(),bin.size(),plan,native.data()));
    assert(word(native,0)==0x10000&&word(native,0x21C)==1&&word(native,0x178)==0&&word(native,0x180)==0);
    const auto pending=word(native,0x184),blocking=word(native,0x18C),exit=word(native,0x194);
    constexpr uint32_t flag=0x1B1u<<3,done=flag|(1u<<19);
    assert(word(native,0x188)==1&&word(native,0x190)==1&&word(native,0x198)==1);
    assert(word(native,pending+16)==87&&word(native,pending+20)==1);
    assert(word(native,pending+4)==1&&word(native,word(native,pending))==flag);
    assert(word(native,pending+12)==1&&word(native,word(native,pending+8))==done);
    assert(word(native,blocking+16)==230&&word(native,blocking+20)==0);
    assert(word(native,blocking+4)==1&&word(native,word(native,blocking))==done);
    assert(word(native,blocking+12)==0&&word(native,exit)==254);
    assert(!mission_bin_plan(bin.data(),bin.size()-1,plan));
    auto dat=file("Media/Mission/mssn0101.dat");std::vector<MissionTagRecord> tags;
    assert(mission_dat_plan(dat.data(),dat.size(),1,tags)&&tags.size()==1&&tags[0].index==0);
    auto mark0=file("Media/Mark/PRESS/JSRF_TEXS_1.JTX"),mark1=file("Media/Mark/PRESS/JSRF_TEXSx1.JTX");
    auto check=[&](const Bytes& b,unsigned color){assert(mark_fixed_texture_size(b.size()));for(size_t i=0;i<b.size();i+=16){for(unsigned j=0;j<8;++j)assert(b[i+j]==255);assert((unsigned(b[i+8])|(unsigned(b[i+9])<<8))==color);for(unsigned j=10;j<16;++j)assert(b[i+j]==0);}};
    check(mark0,0x001F);check(mark1,0xFFE0);assert(mark0!=mark1);
    assert(mark0!=file("Media/Mark/PRESS/JSRF_TEXS_0.JTX")&&mark1!=file("Media/Mark/PRESS/JSRF_TEXSx0.JTX"));
    auto adx=file("Media/Z_ADX/BGM/g_park.adx");assert(adx==file("Media/Z_ADX/BGM/title.adx"));
    assert(adx.size()==3240070&&adx[0]==0x80&&adx[1]==0&&adx[3]==48&&adx[7]==2);
    assert(adx[12]==0&&adx[13]==0x2B&&adx[14]==0xF2&&adx[15]==0);
    for(size_t i=20;i<46;++i)assert(adx[i]==0);
    for(size_t i=52;i<adx.size()-18;++i)assert(adx[i]==0);
    std::puts("JET2_TITLE_STORY_FIXTURE_HOST PASS: chapter1 mission01, stock wait and exit tables, synthetic mark textures and silent ADX");
}
