// Verifica Init e la prima coppia di texture di avvio. La variante DISPLAY usa
// RunFrame e lo stesso backend di presentazione del candidato per console.
// Le risorse sono dati sintetici del bundle; nessun servizio finto.
#include "JSRF/Event/Action.hpp"
#include "JSRF/Event/ActSequence.hpp"
#include "JSRF/Files/Files.hpp"
#include "JSRF/Files/LoadedFiles.hpp"
#include "JSRF/Files/CCacheBuilder.hpp"
#include "JSRF/Menu/CLogoScreen.hpp"
#include "JSRF/Mission/CProgressObject.hpp"
#include "JSRF/Mission/CModel.hpp"
#include "JSRF/Files/MotionFile.hpp"
#include "JSRF/Effect/CLensFlare.hpp"
#include "JSRF/Hud/CTextRenderer.hpp"
#include "JSRF/Sound/CTrtSoundXbox.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "native_boot_media.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" void jet2_core_log(const char*);
extern "C" int Jet2LifecycleClean();
#if defined(JET2_SYNTHETIC_CAPTURE) || defined(JET2_SYNTHETIC_DISPLAY)
#define JET2_SEQUENCE_RUNFRAME
unsigned long HostTicks();
extern "C" unsigned long HostFrameNumber();
#endif

#ifdef JET2_SYNTHETIC_CAPTURE
extern "C" bool Jet2EnableStageCapture();
extern "C" std::uint64_t Jet2StageCaptureSerial();
extern "C" bool Jet2ReadStageCapture(std::uint64_t,void*,size_t);
static bool read_frame(unsigned long drawings) {
    const auto serial=Jet2StageCaptureSerial();
    if(!serial||serial!=drawings)return false;
    constexpr size_t bytes=640*480*4;
    auto* pixels=static_cast<unsigned char*>(std::malloc(bytes));
    if(!pixels)return false;
    const bool captured=Jet2ReadStageCapture(serial,pixels,bytes);
    if(captured){
        // Init può essere nero. Registrare il contenuto senza imporre un
        // colore alla schermata né confondere la lettura con un flip TV.
        unsigned lit=0;
        for(size_t i=0;i<bytes;i+=4)if(pixels[i]|pixels[i+1]|pixels[i+2])++lit;
        char line[124];
        std::snprintf(line,sizeof line,"JET2_CAPTURE READ: 640x480 BGRA frames=%lu nonblack=%u",drawings,lit);
        jet2_core_log(line);
    }
    std::free(pixels);
    return captured;
}
#elif defined(JET2_SYNTHETIC_DISPLAY)
extern "C" bool Jet2DisplayFlips(std::uint32_t*,std::uint32_t);
#endif

static bool ready_fixture() {
    // xsdk risolve game:/ al titolo. Richiedere marker esatto prima di puntare
    // il FileManager ai dati e ai save di prova, mai alla Media commerciale.
    const char marker[]="JET2_SEQUENCE_FIXTURE_V2\n";
    FILE* f=std::fopen("game:/fixture/synthetic_sequence.id","rb");
    if(!f)return false;
    char data[sizeof marker]{};
    const auto got=std::fread(data,1,sizeof data,f);
    const bool ok=got==sizeof(marker)-1 && !std::memcmp(data,marker,sizeof(marker)-1) && !std::ferror(f);
    std::fclose(f);
    return ok && !setenv("JSRF_DATA","game:/fixture",1) &&
                 !setenv("JSRF_SAVE","game:/fixture/save",1);
}
static int finish(int code,const char* msg) {
    if(code)jet2_core_log(msg);
    delete g_lpActMan;
    g_lpActMan=nullptr;
    if(!Jet2LifecycleClean()) {
        jet2_core_log("JET2_SYNTHETIC_SEQUENCE FAIL: shutdown ownership");
        return 90;
    }
    if(!code)jet2_core_log("JET2_SYNTHETIC_SEQUENCE PASS: original Init, progress, font, bank8, text renderer, clean shutdown");
    return code;
}
static bool real_progress() {
    if(!FileCheck(eFILETYPE_PROGRESS,0)||!g_lpProgress)return false;
    auto* p=static_cast<ProgressFile*>(FileGet(eFILETYPE_PROGRESS,0,0,0));
    if(!p||!p->read||!p->motion||p->motion->frames!=2||p->motion->bones!=1||p->models[2])return false;
    for(unsigned i=0;i<2;++i) {
        auto* m=p->models[i];
        if(!m||m->matrixCount!=1||!m->meshes||!m->meshes[0].entry||!m->entryList)return false;
    }
    return true;
}
static bool real_font(const CTextRenderer* t) {
    if(!FileCheck(eFILETYPE_FONT,0)||!t||!t->quad)return false;
    int seen[6]{};
    for(unsigned i=0;i<6;++i) {
        auto key=static_cast<DWORD>(reinterpret_cast<uintptr_t>(FileGet(eFILETYPE_FONT,i,0,0)));
        if(!key||key==0xffffffffu)return false;
        int idx=g_textureSlots.getTexIndex(key);
        if(idx<0||idx>=g_textureCount||!g_textures||!g_textures[idx])return false;
        for(unsigned j=0;j<i;++j)if(seen[j]==idx)return false;
        seen[i]=idx;
        D3DSURFACE_DESC d{};
        D3DTexture_GetLevelDesc(g_textures[idx],0,&d);
        if(d.Width!=4||d.Height!=4)return false;
    }
    for(unsigned sheet=0;sheet<2;++sheet) {
        const auto& spec=g_fontSheets[sheet];
        if(spec.pages<=0||spec.pages>5||spec.firstFile<0||spec.firstFile+spec.pages>6)return false;
        for(int p=0;p<spec.pages;++p)
            for(unsigned buf=0;buf<2;++buf)
                if(t->buffers[buf][sheet].texture[p]!=seen[spec.firstFile+p])return false;
    }
    return true;
}
static bool real_bank() {
    auto* s=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
    if(!s||!s->managers[8])return false;
    const int i=s->FindWavInfo(8);
    if(i<0||!s->wavInfoArrs[i])return false;
    const auto* w=s->wavInfoArrs[i];
    if(w->id!=8||w->count!=16||!w->dataSizes||!w->formats)return false;
    // Le RIFF sono state acquisite tramite il vero FileManager/AddWavInfo.
    // formats punta al buffer file originale ormai rilasciato: non dereferenziare.
    for(unsigned j=0;j<w->count;++j)if(w->dataSizes[j]!=300)return false;
    return true;
}
#ifndef JET2_SEQUENCE_RUNFRAME
// La cache della prova è vuota. Lasciamo che la sequenza registri il
// costruttore della cache e avvii la lettura asincrona delle due texture.
static int check_startup(CActSequence* seq) {
    if(g_lpActMan->GetAction(eACTID_CACHEBUILDER)||g_lpActMan->GetAction(eACTID_LOGOS)||
       FileCheck(eFILETYPE_LOGO,0)||!IsFileLoaderNotAllocated())
        return finish(12,"JET2_STARTUP FAIL: stale state");
    g_lpActMan->ActionExec();
    auto* cache=static_cast<CCacheBuilder*>(g_lpActMan->GetAction(eACTID_CACHEBUILDER));
    if(g_lpActMan->m_bFatal||seq->m_NextMethod!=eSEQUENCE_LoadLogos||!cache||
       cache->m_lpParent!=seq||cache->active||cache->currentTable!=-1||
       cache->state!=eCACHESTATE_PICKTABLE||cache->pathCnt||cache->cacheTablePaths)
        return finish(13,"JET2_STARTUP FAIL: cache initialization");
    jet2_core_log("JET2_STARTUP CACHE: cold cache builder registered");
    bool queued=false;
    for(unsigned tick=0;tick<240;++tick) {
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal||g_lpActMan->GetAction(eACTID_CACHEBUILDER)!=cache)
            return finish(14,"JET2_STARTUP FAIL: scheduler or lost cache");
        if(seq->m_NextMethod==eSEQUENCE_StartLogos)queued=true;
        else if(seq->m_NextMethod==eSEQUENCE_WaitDestructLogos) {
            auto* screen=static_cast<CLogoScreen*>(g_lpActMan->GetAction(eACTID_LOGOS));
            if(!queued||!g_lpActMan->m_bLogosStarted||!screen||screen->m_lpParent!=seq||
               !screen->quads||!FileCheck(eFILETYPE_LOGO,0)||IsFileLoaderNotAllocated())
                return finish(15,"JET2_STARTUP FAIL: screen registration");
            int slots[2]{};
            for(unsigned i=0;i<2;++i) {
                const auto key=static_cast<DWORD>(reinterpret_cast<uintptr_t>(FileGet(eFILETYPE_LOGO,i,0,0)));
                const auto linked=static_cast<DWORD>(i?screen->legalTexKey:screen->logosTexKey);
                if(key!=0xD1000007+i||key!=linked)return finish(16,"JET2_STARTUP FAIL: texture key");
                slots[i]=g_textureSlots.getTexIndex(key);
                if(slots[i]<0||slots[i]>=g_textureCount||!g_textures||!g_textures[slots[i]])
                    return finish(17,"JET2_STARTUP FAIL: texture slot");
                D3DSURFACE_DESC d{};
                D3DTexture_GetLevelDesc(g_textures[slots[i]],0,&d);
                if(d.Width!=4||d.Height!=4)return finish(18,"JET2_STARTUP FAIL: texture dimensions");
            }
            if(slots[0]==slots[1])return finish(19,"JET2_STARTUP FAIL: shared texture slot");
            jet2_core_log("JET2_STARTUP TEXTURES: two BC1 resources and file loader registered");
            return finish(0,nullptr);
        } else if(queued||seq->m_NextMethod!=eSEQUENCE_LoadLogos)
            return finish(20,"JET2_STARTUP FAIL: unexpected transition");
        Sleep(1);
    }
    return finish(21,"JET2_STARTUP FAIL: screen timeout");
}
#endif
int main() {
    if(!ready_fixture()) {
        jet2_core_log("JET2_SYNTHETIC_SEQUENCE FAIL: fixture marker or isolation");
        return 1;
    }
    if(int status=jet2::xbox360::check_boot_media())return status;
#ifdef JET2_SYNTHETIC_DISPLAY
    jet2_core_log("JET2_DISPLAY ENTRY: native display backend");
#elif defined(JET2_SYNTHETIC_CAPTURE)
    if(!Jet2EnableStageCapture())return 22;
    jet2_core_log("JET2_CAPTURE ENTRY: offscreen backend");
#endif
    g_lpActMan=new CActMan(nullptr,0);
    if(!g_lpActMan||g_lpActMan->m_InitState<0)
        return finish(2,"JET2_SYNTHETIC_SEQUENCE FAIL: constructor");
    g_lpActMan->Init();
    auto* seq=static_cast<CActSequence*>(g_lpActMan->GetAction(eACTID_ACTSEQUENCE));
    if(!seq||!g_lpActMan->m_lpActExecRoot||
       !g_lpActMan->GetAction(eACTID_FILEMANAGER)||
       !g_lpActMan->GetAction(eACTID_SOUNDMANAGER)||
       !g_lpActMan->GetAction(eACTID_ADXSTREAMMANAGER)||
       !g_lpActMan->GetAction(eACTID_FADEMANAGER)||
       seq->m_NextMethod!=eSEQUENCE_Init)
        return finish(3,"JET2_SYNTHETIC_SEQUENCE FAIL: ActRoot registration");
    jet2_core_log("JET2_SYNTHETIC_SEQUENCE INIT root/file/sequence/sound/fade");
    bool seenProgress=false;
#ifdef JET2_SYNTHETIC_DISPLAY
    std::uint32_t initialFlips=0;
    if(!Jet2DisplayFlips(&initialFlips,0))return finish(23,"JET2_DISPLAY FAIL: initial counters");
#endif
#ifdef JET2_SEQUENCE_RUNFRAME
    const auto firstFrame=HostFrameNumber();
    const auto firstTick=HostTicks();
    const auto firstCount=g_lpActMan->m_dwFrameCount;
#endif
    for(unsigned tick=0;tick<240;++tick) {
#ifdef JET2_SEQUENCE_RUNFRAME
        g_lpActMan->RunFrame();
        if(HostTicks()-firstTick!=tick+1||g_lpActMan->m_dwFrameCount-firstCount!=tick+1)
            return finish(10,"JET2_DISPLAY FAIL: logic counters");
        if(tick==0)jet2_core_log("JET2_DISPLAY FRAME: first RunFrame completed");
#else
        g_lpActMan->ActionExec();
#endif
        if(g_lpActMan->m_bFatal)return finish(4,"JET2_SYNTHETIC_SEQUENCE FAIL: scheduler fatal");
        if(!seenProgress&&real_progress()) {
            seenProgress=true;
            jet2_core_log("JET2_SYNTHETIC_SEQUENCE PROGRESS two mesh buffers + two-frame motion");
        }
        if(seq->m_NextMethod!=eSEQUENCE_Init) {
            if(seq->m_NextMethod!=eSEQUENCE_StartBuildCache||g_lpActMan->GetGlobal(eGLOBAL_SAVELOADERR)!=0)
                return finish(5,"JET2_SYNTHETIC_SEQUENCE FAIL: unexpected save/sequence state");
            if(!seenProgress||!real_progress())return finish(6,"JET2_SYNTHETIC_SEQUENCE FAIL: progress");
            auto* text=static_cast<CTextRenderer*>(g_lpActMan->GetAction(eACTID_TEXTRENDERER));
            if(!real_font(text))return finish(7,"JET2_SYNTHETIC_SEQUENCE FAIL: font/text texture");
            if(!real_bank())return finish(8,"JET2_SYNTHETIC_SEQUENCE FAIL: actual bank8");
            jet2_core_log("JET2_SYNTHETIC_SEQUENCE FONT six textures/text renderer");
            jet2_core_log("JET2_SYNTHETIC_SEQUENCE BANK8 16 PCM entries and real manager");
            jet2_core_log("JET2_SYNTHETIC_SEQUENCE STATE StartBuildCache");
#ifdef JET2_SEQUENCE_RUNFRAME
            const auto drawings=HostFrameNumber()-firstFrame;
            char line[120];
            std::snprintf(line,sizeof line,"JET2_DISPLAY COUNTERS logic=%lu frames=%lu",HostTicks()-firstTick,drawings);
            jet2_core_log(line);
            if(!drawings||drawings>tick+1)return finish(11,"JET2_DISPLAY FAIL: present count");
#ifdef JET2_SYNTHETIC_CAPTURE
            if(!read_frame(drawings))return finish(27,"JET2_CAPTURE FAIL: frame readback or serial");
#else
            if(!Jet2DisplayFlips(&initialFlips,drawings))return finish(28,"JET2_DISPLAY FAIL: incomplete flips");
            jet2_core_log("JET2_DISPLAY PRESENT: hardware flips completed during Init");
#endif
            return finish(0,nullptr);
#else
            return check_startup(seq);
#endif
        }
#ifndef JET2_SEQUENCE_RUNFRAME
        Sleep(1);
#endif
    }
    return finish(9,"JET2_SYNTHETIC_SEQUENCE FAIL: timeout before StartBuildCache");
}
