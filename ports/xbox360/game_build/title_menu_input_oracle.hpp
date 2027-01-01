// Gate osservativo del menu originale. Agisce unicamente sul pad XAM
// sintetico al confine hardware prima del prossimo vero RunFrame.
#pragma once
#include "JSRF/Menu/CTitleScreen.hpp"
#include "JSRF/Input/PadHost.hpp"
#include "MUSASHI/MGameGL.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include "JSRF/Event/CFadeManager.hpp"
#include <cstring>

extern "C" void jet2_core_log(const char*);
extern "C" int TitleMenuPadSet(unsigned);
extern "C" unsigned TitleMenuPadReads();
extern "C" unsigned TitleMenuPadButtons();
extern "C" unsigned TitleMenuPadPacket();
extern UINT g_materialRefs[0x1000];
extern "C" bool Jet2ReadStageCapture(std::uint64_t,void*,size_t);
extern "C" std::uint64_t Jet2StageCaptureSerial();
extern "C" unsigned long HostFrameNumber();
#if defined(JET2_SYNTHETIC_TITLE_LIVE) || defined(JET2_SYNTHETIC_TITLE_RECONNECT)
#define JET2_TITLE_PAD_PORT 2
#else
#define JET2_TITLE_PAD_PORT 0
#endif
namespace jet2_title_menu_input {
constexpr unsigned duration=180;
inline bool fixture_ready(){
    const char expected[]="JET2_TITLE_MENU_INPUT_FIXTURE_V1\n";
    char actual[sizeof expected]{};
    FILE* f=std::fopen("game:/fixture/synthetic_title_menu_input.id","rb");
    if(!f)return false;
    bool ok=std::fread(actual,1,sizeof actual,f)==sizeof(expected)-1&&!std::ferror(f)&&!std::memcmp(actual,expected,sizeof(expected)-1);
    std::fclose(f);return ok;
}
struct Step { unsigned state; int cursor; unsigned press,held,release,menuFrames,lastDirection,next; };
// Ogni azione simula soltanto un pacchetto del pad; l'oracolo esige le
// transizioni realmente prodotte da CTitleScreen::Exec0Default.
constexpr Step expected[]={
    {2,0,0,0,0,0,0,1},
    {3,0,1,1,0,0,0,0},
    {3,0,0,0,1,0,0,1},
    {4,0,1,1,0,0,0,0},
    {4,0,0,0,1,1,0,2},
    {4,2,0x2000,0x2000,0,2,2,0},
    {4,2,0,0,0x2000,3,0,3},
    {4,0,0x1000,0x1000,0,4,1,0},
    {4,0,0,0,0x1000,5,0,0}
};
struct Observation {
    unsigned phase=0,lastFrame=0,lastReads=0;
    CTitleScreen* owner=nullptr;
    bool finished=false,primed=false;
    int materials[3]={-1,-1,-1};
    DWORD observedColors[3]{};
    bool materialRegistered=false;
    const char* inspect_materials(const CTitleScreen* screen){
        constexpr DWORD initial[]={0xFF224466,0xFF336699,0xFF4488CC};
        if(!g_materialSlots||!g_pMGameGLInterface||!screen->models)return "title menu material table missing";
        DWORD colors[3]{};
        for(unsigned i=0;i<3;++i){
            auto* model=screen->models[4+i];
            if(!model||model->wholeMesh||model->matrixCount!=1||model->textureKeyCount!=1||!model->textureKeys||
               !model->meshes||model->meshes[0].partCount!=1||!model->meshes[0].parts)
                return "title menu synthetic material model layout";
            const int slot=model->meshes[0].parts[0].texture;
            if(slot<0||unsigned(slot)>=g_materialSlotCount||slot>=0x1000||
               DWORD(slot)!=model->textureKeys[0]||!g_materialSlots[slot].inUse||g_materialRefs[slot]!=1||
               (materialRegistered&&slot!=materials[i]))
                return "title menu material ownership";
            materials[i]=slot;
            if(g_pMGameGLInterface->GetMaterialPart(slot,1,&colors[i])!=0)
                return "title menu material read";
            const DWORD desired=screen->state==4?(screen->menuCursor==int(i)?0xFFFFA000:0xFF646464):initial[i];
            if(colors[i]!=desired)return "title menu actual diffuse palette";
            observedColors[i]=colors[i];
        }
        if(materials[0]==materials[1]||materials[0]==materials[2]||materials[1]==materials[2])
            return "title menu material alias";
        materialRegistered=true;
        return nullptr;
    }
    const char* inspect(CTitleScreen* screen){
        if(!screen)return owner&&!finished?"title menu retired prematurely":nullptr;
        if(owner&&owner!=screen)return "title menu owner replaced";
        owner=screen;
        if(screen->chosen||screen->saveExists)return "title menu selection/save must remain absent";
        if(!g_inputs[JET2_TITLE_PAD_PORT].connected)return "scripted pad0 did not reach actual Musashi";
#if defined(JET2_SYNTHETIC_TITLE_LIVE) || defined(JET2_SYNTHETIC_TITLE_RECONNECT)
        for(unsigned i=0;i<4;++i)if(i!=JET2_TITLE_PAD_PORT)
#else
        for(unsigned i=1;i<4;++i)
#endif
            if(g_inputs[i].connected||g_inputs[i].pressedButtonMask||g_inputs[i].heldButtonMask||
               g_inputs[i].releasedButtonMask)return "unexpected pad on other ports";
        if(const auto* issue=inspect_materials(screen))return issue;
        if(finished){
            if(screen->state!=4||screen->menuCursor!=0||g_inputs[JET2_TITLE_PAD_PORT].heldButtonMask||
               g_inputs[JET2_TITLE_PAD_PORT].pressedButtonMask)return "title menu changed after script";
            return nullptr;
        }
        if(!phase&&screen->state<2){
            // PollDevices copia il DIJOYSTATE precedente nel tracker (ReadDevices),
            // POI RefreshDevices chiama CGamepad::Poll. Un pacchetto XAM
            // entra quindi nel gioco al tick successivo. Lo anticipiamo
            // al frame61 naturale, senza anticipare lo stato del titolo.
            if(screen->state==1&&screen->frameCount==61&&!primed){
                if(g_inputs[JET2_TITLE_PAD_PORT].downButtonMask||g_inputs[JET2_TITLE_PAD_PORT].heldButtonMask||TitleMenuPadButtons()||TitleMenuPadPacket()||!TitleMenuPadSet(1))
                    return "title menu physical Start prime";
                primed=true;jet2_core_log("JET2_TITLE_MENU_INPUT PRIME: frame61 physical Start queued, tracker one tick behind");
            }
            return nullptr;
        }
        if(!primed)return "missing native tracker prime";
        const auto e=expected[phase];
        const auto& input=g_inputs[JET2_TITLE_PAD_PORT];
        const unsigned readCount=TitleMenuPadReads();
        char line[270];
        std::snprintf(line,sizeof line,
            "JET2_TITLE_MENU_INPUT STEP phase=%u frame=%u state=%u cursor=%d press=%u held=%u release=%u menu=%u direction=%u reads=%u",
            phase,screen->frameCount,screen->state,screen->menuCursor,input.pressedButtonMask,input.heldButtonMask,
            input.releasedButtonMask,screen->menuFrames,screen->lastDirection,readCount);
        jet2_core_log(line);
        // raw DIJOYSTATE traccia ANCHE il confine: Start fisico è byte8,
        // A fisico è byte0 (mask4), le parole native PPC sono normalizzate
        // solo in PadHost. XAM deve essere un pacchetto davanti al tracker.
        const auto& pad=g_lpMusashi->controllers[JET2_TITLE_PAD_PORT];
        const auto* rawA=reinterpret_cast<const unsigned char*>(&pad.buttonsA);
        const auto* rawC=reinterpret_cast<const unsigned char*>(&pad.buttonsC);
        constexpr unsigned boundary[]={0,0x10,2,1};
        const unsigned packet=TitleMenuPadPacket(),buttons=TitleMenuPadButtons();
        char rawLine[230];std::snprintf(rawLine,sizeof rawLine,
            "JET2_TITLE_MENU_INPUT RAW phase=%u frame=%u packet=%u boundary=%u trackerStart=%u trackerA=%u hat=%d down=%u armed=%u",
            phase,screen->frameCount,packet,buttons,unsigned(rawC[0]),unsigned(rawA[0]),pad.hat,input.downButtonMask,input.armedButtonMask);
        jet2_core_log(rawLine);
        const int wantHat=e.held==0x2000?18000:e.held==0x1000?0:-1;
        if(packet!=(phase<8?phase+1:8)||buttons!=boundary[e.next]||rawC[0]!=(e.held==1?0x80:0)||rawA[0]||pad.hat!=wantHat||input.armedButtonMask!=0xFFFFFFFFu)
            return "original XAM/tracker one-tick raw packet or armed mask";
        constexpr unsigned stateFrames[]={0,0,1,0,1,0,1,0,1};
        if(screen->frameCount!=62+phase||screen->animFrame!=1.0f||screen->stateFrames!=stateFrames[phase]||
           screen->directionFrames!=0||screen->state!=e.state||screen->menuCursor!=e.cursor||screen->menuFrames!=e.menuFrames||
           screen->lastDirection!=e.lastDirection||input.pressedButtonMask!=e.press||
           input.heldButtonMask!=e.held||input.releasedButtonMask!=e.release||
           input.downButtonMask!=e.held||input.lStickMagnitude!=0||
           readCount<=lastReads||(phase&&screen->frameCount!=lastFrame+1)||
           (!!screen->pressSeen!=(phase!=0)))return "native title menu transition or input edge";
        if(screen->state==4){
            char palette[180];std::snprintf(palette,sizeof palette,
              "JET2_TITLE_MENU_INPUT MATERIAL phase=%u cursor=%d slots=%d,%d,%d colors=%08x,%08x,%08x",
              phase,screen->menuCursor,materials[0],materials[1],materials[2],
              unsigned(observedColors[0]),unsigned(observedColors[1]),unsigned(observedColors[2]));
            jet2_core_log(palette);
        }
        const unsigned next=phase+1<sizeof expected/sizeof expected[0]?expected[phase+1].next:0;
        if(!TitleMenuPadSet(next))return "invalid next XAM packet";
        lastFrame=screen->frameCount;lastReads=readCount;
        finished=++phase==sizeof expected/sizeof expected[0];
        if(finished)jet2_core_log("JET2_TITLE_MENU_INPUT STATE: natural PressStart and menu cursor roundtrip, no selection");
        return nullptr;
    }
    unsigned pixelMask=0;
    std::uint64_t lastPixelSerial=0;
    // Dopo inspect() che ha convalidato l'ultimo tick: i tre rilasci
    // (phase 4,6,8) hanno colori stabili e cursore 0,2,0. Readback del
    // frame già presentato, nessuna Draw o modifica del menu originale.
    const char* inspect_pixels(const CTitleScreen* screen,unsigned long beforeFrame,std::uint64_t beforeSerial){
        if(!screen||!phase)return nullptr;
        const unsigned k=phase==5?0:phase==7?1:phase==9?2:3;
        if(k==3||(pixelMask&(1u<<k)))return nullptr;
        const int cursor=k==1?2:0;
        const auto* fade=static_cast<const CFadeManager*>(g_lpActMan->GetAction(eACTID_FADEMANAGER));
        const auto serial=Jet2StageCaptureSerial();
        if(screen->state!=4||screen->menuCursor!=cursor||!fade||!fade->m_bFadeOver||fade->m_dwCurrentColour!=0)
            return "title menu palette capture state/fade";
        if(HostFrameNumber()!=beforeFrame+1||serial!=beforeSerial+1||serial<=lastPixelSerial)
            return "title menu palette stale capture";
        constexpr unsigned W=640,H=480,bytes=W*H*4;
        auto* raw=static_cast<unsigned char*>(std::malloc(bytes));if(!raw)return "title menu capture allocation";
        bool ok=Jet2ReadStageCapture(serial,raw,bytes);
        unsigned checked=0,errors=0;
        if(ok){
            // Dal SetProjection originale, eye (32,-24,-3900): x448.37..555.35,
            // y90.23..133.02,218.60..261.40,346.98..389.77. Guard 6 px;
            // non fare ipotesi sui pixel della scena demo dietro ai rettangoli.
            constexpr int y0[]={90,218,346},y1[]={134,262,390},guard=6;
            for(int i=0;i<3;++i)for(int y=y0[i]+guard;y<y1[i]-guard;++y)
                for(int x=448+guard;x<556-guard;++x){
                    const auto* p=raw+4*(y*W+x);
                    const int rgb[3]={i==cursor?255:100,i==cursor?160:100,i==cursor?0:100};
                    ++checked;
                    if(std::abs(int(p[2])-rgb[0])>8||std::abs(int(p[1])-rgb[1])>8||std::abs(int(p[0])-rgb[2])>8)++errors;
                }
            constexpr const char* files[]={"game:/jet2_title_menu_first.ppm","game:/jet2_title_menu_down.ppm","game:/jet2_title_menu_up.ppm"};
            FILE* f=std::fopen(files[k],"wb");if(!f)ok=false;
            else{
                ok=std::fprintf(f,"P6\n640 480\n255\n")>0;
                for(unsigned y=0;y<H&&ok;++y){
                    unsigned char row[W*3];
                    for(unsigned x=0;x<W;++x){auto* p=raw+4*(y*W+x);row[3*x]=p[2];row[3*x+1]=p[1];row[3*x+2]=p[0];}
                    ok=std::fwrite(row,1,sizeof row,f)==sizeof row;
                }
                ok=std::fclose(f)==0&&ok;
            }
        }
        std::free(raw);
        char line[180];std::snprintf(line,sizeof line,
            "JET2_TITLE_MENU_INPUT PIXELS phase=%u cursor=%d frame=%u serial=%llu checked=%u errors=%u",
            k,cursor,screen->frameCount,static_cast<unsigned long long>(serial),checked,errors);
        jet2_core_log(line);
        if(!ok||checked!=9216||errors)return "title menu actual palette pixels";
        pixelMask|=1u<<k;lastPixelSerial=serial;
        return nullptr;
    }
    bool pixels_complete()const{return pixelMask==7;}
    bool complete() const {
        if(!finished||phase!=9||TitleMenuPadReads()<=lastReads||!materialRegistered||!g_materialSlots)return false;
        for(int slot:materials)
            if(slot<0||unsigned(slot)>=g_materialSlotCount||slot>=0x1000||g_materialRefs[slot]||g_materialSlots[slot].inUse)
                return false;
        jet2_core_log("JET2_TITLE_MENU_INPUT RELEASE: all three original material ownership slots retired");
        return true;
    }
};
}
