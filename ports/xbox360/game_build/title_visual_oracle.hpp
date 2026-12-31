#pragma once
// Osservatore del CTitleScreen originale, dopo RunFrame e swapDefault reali.
// Nessuna chiamata Draw o scrittura dello stato di gioco nell'harness.
#include "JSRF/Menu/CTitleScreen.hpp"
#include "JSRF/Menu/CUncoveredPauseMenu.hpp"
#include "JSRF/Files/LoadedFiles.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "JSRF/Event/CFadeManager.hpp"
#include "MUSASHI/MGameGL.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

extern "C" void Jet2TitleVisualTrace(bool);
extern "C" bool Jet2ReadStageCapture(std::uint64_t,void*,size_t);
extern "C" std::uint64_t Jet2StageCaptureSerial();
extern "C" unsigned long HostFrameNumber();
extern "C" void jet2_core_log(const char*);

namespace jet2_title_visual {
constexpr unsigned duration=180,motionFrames=24;
constexpr DWORD key=0xD1000009;
constexpr unsigned W=640,H=480,bytes=W*H*4;

inline bool fixture_ready(){
    constexpr char marker[]="JET2_TITLE_VISUAL_FIXTURE_V1\n";
    FILE* f=std::fopen("game:/fixture/synthetic_title_visual.id","rb");if(!f)return false;
    char actual[sizeof marker]{};
    const bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(marker)-1&&
        !std::memcmp(actual,marker,sizeof(marker)-1)&&!std::ferror(f);
    std::fclose(f);return ok;
}
inline bool valid_loaded(const TitleFile* title){
    if(!title||!title->loaded||title->modelCount!=7||title->partTexturesCount!=7||
       title->textureCount!=1||title->motionCount!=1||!title->models||
       !title->motions||!title->motions[0]||title->motions[0]->frames!=motionFrames||
       !title->textures||title->textures[0]!=key||!title->partTextures)
        return false;
    const auto* motion=title->motions[0];
    if(motion->bones!=1||motion->channels!=1||!motion->keys||motion->keys[0].channels!=1||
       !motion->keys[0].arrays.translation)return false;
    for(unsigned i=0;i<motionFrames;++i){
        const auto& v=motion->keys[0].arrays.translation[i];
        const float expect=i<6?0.f:i<18?2.f*float(i-5):24.f;
        if(v.x!=expect||v.y!=0.f||v.z!=0.f)return false;
    }
    auto* model=title->models[3];
    if(!model||model->drawMode!=0||model->drawKind!=0||(model->flags&0x41)!=0x40||
       model->matrixCount!=1||!model->meshes||!model->meshes[0].entry||
       model->meshes[0].partCount!=1||!model->meshes[0].parts||
       model->meshes[0].parts[0].triangles!=2||model->meshes[0].parts[0].partTextureIndex||
       !model->partTextures||model->partTextures!=title->partTextures[3]||
       model->partTextures[0]!=1||model->partTextures[1]!=key||!model->matrices)
        return false;
    const int slot=g_textureSlots.getTexIndex(key);
    if(slot<0||UINT(slot)>=g_textureCount||!g_textures||!g_textures[slot]||
       model->GetPartTexture(0)!=slot)return false;
    D3DSURFACE_DESC d{};D3DTexture_GetLevelDesc(g_textures[slot],0,&d);
    return d.Width==4&&d.Height==4;
}
struct Bounds {int x0,y0,x1,y1;};
constexpr Bounds area[2]={{127,176,256,304},{384,176,513,304}};
constexpr int guard=6;
inline bool in_area(const Bounds& b,int x,int y,int g){
    return x>=b.x0+g&&x<b.x1-g&&y>=b.y0+g&&y<b.y1-g;
}
inline bool is_magenta(const unsigned char* bgra){
    return bgra[0]>=247&&bgra[1]<=8&&bgra[2]>=247;
}
inline bool capture(unsigned phase,unsigned state,unsigned anim,unsigned frameCount,std::uint64_t serial) {
    auto* raw=static_cast<unsigned char*>(std::malloc(bytes));if(!raw)return false;
    bool ok=Jet2ReadStageCapture(serial,raw,bytes);
    unsigned checked=0,errors=0,inside=0;
    if(ok){
        const auto& b=area[phase];
        for(int y=0;y<int(H);++y)for(int x=0;x<int(W);++x){
            const auto* col=raw+(y*W+x)*4;
            const bool inner=in_area(b,x,y,guard);
            if(!inner&&in_area(b,x,y,-guard))continue;
            // Solo il colore diagnostico del titolo ha vincoli: non si
            // presume nero il resto della scena/missione effettivamente disegnata.
            ++checked;if(inner)++inside;
            if(is_magenta(col)!=inner)++errors;
        }
        const char* path=phase?"game:/jet2_title_visual_end.ppm":"game:/jet2_title_visual_start.ppm";
        FILE* f=std::fopen(path,"wb");
        if(!f)ok=false;
        else{
            ok=std::fprintf(f,"P6\n640 480\n255\n")>0;
            for(unsigned y=0;y<H&&ok;++y){
                unsigned char row[W*3];
                for(unsigned x=0;x<W;++x){
                    auto* v=raw+(y*W+x)*4;row[3*x]=v[2];row[3*x+1]=v[1];row[3*x+2]=v[0];
                }
                ok=std::fwrite(row,1,sizeof row,f)==sizeof row;
            }
            ok=std::fclose(f)==0&&ok;
        }
    }
    std::free(raw);
    char line[180];
    std::snprintf(line,sizeof line,
        "JET2_TITLE_VISUAL PIXELS phase=%u state=%u anim=%u frame=%u serial=%llu checked=%u inside=%u errors=%u",
        phase,state,anim,frameCount,static_cast<unsigned long long>(serial),checked,inside,errors);
    jet2_core_log(line);
    return ok&&checked>290000&&inside>13000&&!errors;
}
struct Observer {
    unsigned state=~0u,visualMask=0;
    std::uint64_t firstSerial=0;
    float firstX=0;
    // Chiamare dopo ciascun g_lpActMan->RunFrame(), con i contatori
    // salvati prima. Il modello osservato e' quello del titolo residente.
    const char* inspect(CTitleScreen* screen,unsigned long beforeFrame,std::uint64_t beforeSerial){
        if(!screen)return nullptr;
        if(screen->state!=state){
            if((state==~0u&&screen->state!=0)||(state!=~0u&&screen->state!=state+1)||screen->state>2)
                return "title visual state chronology";
            state=screen->state;
            if((state==1&&screen->frameCount!=61)||(state==2&&screen->frameCount!=84))
                return "title visual original timing";
            char line[110];std::snprintf(line,sizeof line,"JET2_TITLE_VISUAL STATE %u frame=%u",state,screen->frameCount);
            jet2_core_log(line);
        }
        const auto* fade=static_cast<const CFadeManager*>(g_lpActMan->GetAction(eACTID_FADEMANAGER));
        if(!fade)return "missing real fade manager";
        if(!fade->m_bFadeOver||fade->m_dwCurrentColour!=0)return nullptr;
        unsigned phase=2;
        if(state==1&&screen->animFrame>=0&&screen->animFrame<=5&&!visualMask)phase=0;
        if(state==2&&screen->animFrame==motionFrames-1&&visualMask==1)phase=1;
        if(phase==2)return nullptr;
        const auto serial=Jet2StageCaptureSerial();
        if(HostFrameNumber()==beforeFrame&&serial==beforeSerial)return nullptr;
        if(HostFrameNumber()!=beforeFrame+1||serial!=beforeSerial+1)return "title visual stale or ambiguous capture";
        auto* m=screen->models[3];
        if(!m||!m->matrices||!std::isfinite(m->matrices[0].m[12]))return "missing actual model matrix";
        const float tx=m->matrices[0].m[12],ty=m->matrices[0].m[13],tz=m->matrices[0].m[14];
        const float wantX=phase?-8.f:-32.f;
        char line[180];
        std::snprintf(line,sizeof line,"JET2_TITLE_VISUAL MATRIX phase=%u tx=%.3f ty=%.3f tz=%.3f",phase,tx,ty,tz);
        jet2_core_log(line);
        // Salva comunque il frame autentico per diagnosi della proiezione.
        const bool pixels=capture(phase,state,unsigned(screen->animFrame),screen->frameCount,serial);
        if(!std::isfinite(ty)||!std::isfinite(tz)||std::abs(tx-wantX)>0.25f||
           std::abs(ty-24.f)>0.25f||std::abs(tz-3900.f)>0.5f)return "title visual native view/motion matrix";
        if(phase&&(serial<=firstSerial||std::abs(tx-firstX-24.f)>0.25f))return "title visual native movement";
        if(!pixels)return "title visual actual PPM";
        if(!phase){firstSerial=serial;firstX=tx;}
        visualMask|=1u<<phase;
        return nullptr;
    }
    bool complete()const{return state==2&&visualMask==3;}
    bool freed()const{return g_textureSlots.getTexIndex(key)<0;}
};
} // namespace jet2_title_visual
