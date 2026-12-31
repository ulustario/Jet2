// Usa il generatore reale host/shaders.cpp e le sue key note; niente risorse gioco.
#include "xd3d.h"
#include "snow.h"
#include "shaderlist.h"
#include "progress_vertex_program.inc"
#include "live_player_vertex_programs.inc"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <iterator>

extern "C" {
DWORD D3D__RenderState[RS_MAX]{};
DWORD D3D__TextureState[4][32]{};
}
// Neve avanzata non appartiene alla baseline Xbox originale. Se un percorso
// escluso viene invocato, fallire anziché alterarne il sorgente.
const char* const SNOW_CONSTANTS_SOURCE="";
std::string SnowToneSource(const char*,bool){throw std::runtime_error("snow non baseline");}
std::string SnowFunctionsSource(bool){throw std::runtime_error("snow non baseline");}
std::string SnowStartSource(uint32_t){throw std::runtime_error("snow non baseline");}
std::string SnowTexelSource(uint32_t s){if(s)throw std::runtime_error("snow non baseline");return {};}
std::string SnowEndSource(uint32_t){throw std::runtime_error("snow non baseline");}

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    unsetenv("JSRF_VIEW"); // audit del renderer normale
    const std::filesystem::path dir=argv[1];
    std::filesystem::create_directories(dir);
    std::ofstream inventory(dir/"inventory.tsv");
    if(!inventory)return 3;
    auto save=[&](const char* stage,unsigned index,const std::string& code) {
        const auto name=std::string(stage)+"_"+std::to_string(index)+".hlsl";
        std::ofstream out(dir/name);out<<code;
        if(!out)throw std::runtime_error("scrittura HLSL fallita");
        inventory<<stage<<'\t'<<index<<"\tready\t"<<name<<'\n';
    };
    auto skip=[&](const char* stage,unsigned index,const char* why){inventory<<stage<<'\t'<<index<<'\t'<<why<<"\t-\n";};
    for(unsigned i=0;i<std::size(LISTED_VERTICES);++i) {
        const auto* v=LISTED_VERTICES[i];
        if(v[0]>>16){skip("vs",i,"program-hash-only");continue;}
        if(v[1]&(FIXED_SNOW|FIXED_SNOW_SKY)){skip("vs",i,"snow-modern");continue;}
        save("vs",i,FixedVertexSource(v+1,std::uint16_t(v[0])));
    }
    const auto* p=LISTED_PIXELS;
    const auto* end=p+std::size(LISTED_PIXELS);
    for(int i=0;i<LISTED_PIXEL_COUNT;++i) {
        std::uint32_t key[PIXEL_KEY_SIZE]{};
        if(end-p<2)return 4;
        const std::uint64_t used=p[0]|std::uint64_t(p[1])<<32;p+=2;
        if(used>>48)return 4;
        for(unsigned w=0;w<48;++w)if(used>>w&1){
            if(p==end)return 4;key[w]=*p++;
        }
        if(key[PIXEL_KEY_SNOW]){skip("ps",i,"snow-modern");continue;}
        save("ps",unsigned(i),PixelSource(key,PIXEL_KEY_SIZE));
    }
    if(p!=end||!inventory)return 5;
    // Primo draw reale CStage, run 52811990322 job 163478410678.
    // Key fixed-function ottenuta dal generatore originale: texture0 2D,
    // stage0 MODULATE (texture * diffuse), stage1 MODULATE senza texture
    // (current), specular attivo, alpha test GREATER. Nessun byte game.
    // Il sorgente deve corrispondere a TUTTI i valori dal lookup guest.
    std::uint32_t stagePixel[PIXEL_KEY_SIZE]{};
    stagePixel[1]=5; stagePixel[3]=1; stagePixel[4]=2;
    stagePixel[8]=4; stagePixel[10]=2; stagePixel[12]=4;
    stagePixel[14]=2; stagePixel[16]=1; // arg2 diffuse, result current
    stagePixel[17]=4; stagePixel[19]=2; stagePixel[20]=1;
    stagePixel[21]=4; stagePixel[23]=2; stagePixel[24]=1; stagePixel[25]=1;
    const auto stageSource=PixelSource(stagePixel,PIXEL_KEY_SIZE);
    std::uint64_t stageHash=UINT64_C(0xcbf29ce484222325);
    std::uint32_t stageCrc=UINT32_C(0xffffffff);
    for(char ch:stageSource) {
        const auto b=std::uint8_t(ch);
        stageHash=(stageHash^b)*UINT64_C(0x100000001b3);
        stageCrc^=b;
        for(unsigned j=0;j<8;++j)
            stageCrc=(stageCrc>>1)^(stageCrc&1?UINT32_C(0xedb88320):0);
    }
    if(stageSource.size()!=1935||stageHash!=UINT64_C(0x71525aef38fb9ce4)||
       ~stageCrc!=UINT32_C(0xbdb4bf81))
        throw std::runtime_error("CStage pixel source differs from observed guest lookup");
    save("ps",unsigned(LISTED_PIXEL_COUNT),stageSource);
    // Primo draw progress di CPlayDemo, run 52955761641 job 163958334030: programma
    // g_plainProgram0 (12 istruzioni) e mask 0x0007 osservata dal guest.
    // Header generato dal gitlink originale, nessuna duplicazione del programma.
    static_assert(std::size(progressVertexProgram)==50);
    static_assert(progressVertexProgram[0]==0x000c2078);
    const auto progressSource=ProgramVertexSource(progressVertexProgram+1,progressVertexProgram[0]>>16,0x0007);
    std::uint64_t progressHash=UINT64_C(0xcbf29ce484222325);
    std::uint32_t progressCrc=UINT32_C(0xffffffff);
    for(char ch:progressSource) {
        const auto b=std::uint8_t(ch);
        progressHash=(progressHash^b)*UINT64_C(0x100000001b3);
        progressCrc^=b;
        for(unsigned j=0;j<8;++j)
            progressCrc=(progressCrc>>1)^(progressCrc&1?UINT32_C(0xedb88320):0);
    }
    if(progressSource.size()!=5133||progressHash!=UINT64_C(0xcacd664237aa095f)||
       ~progressCrc!=UINT32_C(0x6e7d1362))
        throw std::runtime_error("CProgress vertex source differs from observed guest lookup");
    save("vs",unsigned(std::size(LISTED_VERTICES)),progressSource);
    // La variante live CMD72 usa la mesh pesata 0x1218 (attributi 0..5);
    // DrawPartsByMaterial sceglie esattamente il row[0][8] dal materiale
    // sentinel FFFFFF, quindi outline scaled row0. Non aggiungere altri
    // programmi finché una scelta effettiva non è derivabile dal sorgente.
    auto player=[&](unsigned index,const DWORD* words,unsigned count,uint64_t fnv,uint32_t crc,size_t bytes){
        if((((words[0]>>16)*4)+2)!=count)throw std::runtime_error("player program length");
        const auto source=ProgramVertexSource(words+1,words[0]>>16,0x003f);
        uint64_t hash=UINT64_C(0xcbf29ce484222325);uint32_t checksum=UINT32_C(0xffffffff);
        for(unsigned char ch:source){hash=(hash^ch)*UINT64_C(0x100000001b3);checksum^=ch;
            for(unsigned j=0;j<8;++j)checksum=(checksum>>1)^(checksum&1?UINT32_C(0xedb88320):0);}
        if(source.size()!=bytes||hash!=fnv||~checksum!=crc)throw std::runtime_error("live player source mismatch");
        save("vs",index,source);
    };
    static_assert(std::size(g_layeredProgram08)==138&&g_layeredProgram08[0]==0x00222078);
    static_assert(std::size(g_scaledProgram0)==126&&g_scaledProgram0[0]==0x001f2078);
    player(unsigned(std::size(LISTED_VERTICES))+1,g_layeredProgram08,std::size(g_layeredProgram08),UINT64_C(0x8e83aa3e7e19bdbb),UINT32_C(0x20e90cc9),7778);
    player(unsigned(std::size(LISTED_VERTICES))+2,g_scaledProgram0,std::size(g_scaledProgram0),UINT64_C(0xf7b07a16d7755556),UINT32_C(0xb4f001cd),7451);
    return inventory?0:6;
}
