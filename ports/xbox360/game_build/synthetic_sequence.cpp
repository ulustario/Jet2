// Verifica Init e la prima coppia di texture di avvio. La variante DISPLAY usa
// RunFrame e lo stesso backend di presentazione del candidato per console.
// Le risorse sono dati sintetici del bundle; nessun servizio finto.
#include "JSRF/Event/Action.hpp"
#include "JSRF/Event/ActSequence.hpp"
#include "JSRF/Files/Files.hpp"
#include "JSRF/Files/LoadedFiles.hpp"
#include "JSRF/Files/CCacheBuilder.hpp"
#include "JSRF/Menu/CLogoScreen.hpp"
#ifdef JET2_SYNTHETIC_TITLE
#include "JSRF/Menu/CUncoveredPauseMenu.hpp"
#endif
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
#ifdef JET2_SYNTHETIC_TITLE_FULL_PRELOAD
#ifndef JET2_SYNTHETIC_TITLE
#error "full preload gate requires TITLE"
#endif
#include "title_preload_oracle.hpp"
#endif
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
    #ifdef JET2_SYNTHETIC_TITLE
    if(!ok)return false;
    constexpr char titleMarker[]="JET2_TITLE_FIXTURE_V1\n";
    FILE* titleFile=std::fopen("game:/fixture/synthetic_title.id","rb");
    if(!titleFile)return false;
    char titleData[sizeof titleMarker]{};
    const auto titleBytes=std::fread(titleData,1,sizeof titleData,titleFile);
    const bool titleOk=titleBytes==sizeof(titleMarker)-1 &&
        !std::memcmp(titleData,titleMarker,sizeof(titleMarker)-1) && !std::ferror(titleFile);
    std::fclose(titleFile);
    if(!titleOk)return false;
#ifdef JET2_SYNTHETIC_TITLE_FULL_PRELOAD
    if(!title_preload::initially_empty_cache())return false;
#endif
#endif
    return ok && !setenv("JSRF_DATA","game:/fixture",1) &&
                 !setenv("JSRF_SAVE","game:/fixture/save",1);
}
static int finish(int code,const char* msg) {
    if(code)jet2_core_log(msg);
#ifdef JET2_SYNTHETIC_TITLE_FULL_PRELOAD
    if(g_lpActMan&&g_lpActMan->GetAction(eACTID_FILEMANAGER)){
        if(!title_preload::release_loaded())code=41;
        else if(!code)jet2_core_log("JET2_SYNTHETIC_TITLE_FULL_PRELOAD RELEASE: original FileFree in reverse order");
    }
#endif
#ifdef JET2_SYNTHETIC_TITLE
    // Il gate si arresta prima della creazione di CTitleScreen. La sequenza
    // originale non possiede ancora il titolo: liberarlo con il vero FileFree.
    if(g_lpActMan&&g_lpActMan->GetAction(eACTID_FILEMANAGER)&&FileCheck(eFILETYPE_TITLE,0)) {
        FileFree(eFILETYPE_TITLE,0);
        if(FileCheck(eFILETYPE_TITLE,0))code=40;
        else jet2_core_log("JET2_SYNTHETIC_TITLE RELEASE: actual title FileFree");
    }
#endif
    delete g_lpActMan;
    g_lpActMan=nullptr;
    if(!Jet2LifecycleClean()) {
        jet2_core_log("JET2_SYNTHETIC_SEQUENCE FAIL: shutdown ownership");
        return 90;
    }
    #if defined(JET2_SYNTHETIC_TITLE_FULL_PRELOAD)
    if(!code)jet2_core_log("JET2_SYNTHETIC_TITLE_FULL_PRELOAD PASS: real 12 resources, loader retired, cache written and clean shutdown");
    #elif defined(JET2_SYNTHETIC_TITLE)
    if(!code)jet2_core_log("JET2_SYNTHETIC_TITLE PASS: real title DAT/BIN/demo registration, loader index1, clean shutdown");
#endif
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
#ifdef JET2_SYNTHETIC_TITLE
#ifdef JET2_SYNTHETIC_TITLE_FULL_PRELOAD
// Nessuna iniezione di stato, skip del logo, uso diretto dei reader o fileIndex.
// Fermarsi al primo tick senza FileLoader, prima della fase cache builder successiva.
static int check_full_preload(CActSequence* seq,CLogoScreen* screen,CFileLoader* loader) {
    using namespace title_preload;
    unsigned previous=1;
    for(unsigned tick=0;tick<2000;++tick) {
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal||seq->m_NextMethod!=eSEQUENCE_WaitDestructLogos||
           g_lpActMan->GetAction(eACTID_LOGOS)!=screen||screen->skipAttempted)
            return finish(42,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: logo/scheduler");
        auto* current=static_cast<CFileLoader*>(g_lpActMan->GetAction(eACTID_FILELOADER));
        if(current&&current!=loader)return finish(43,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: loader identity");
        if(current&&current->cancelRequested)return finish(44,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: canceled loader");
        const auto now=current?current->fileIndex:count;
        if(now<previous||now>count||now>previous+1)
            return finish(45,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: unexpected index transition");
        if(now>previous){
            // Oracle esplicito su ogni passaggio, compreso il MARKDEFAULT finale.
            if(!check_loaded_index(previous)){
                char line[128];std::snprintf(line,sizeof line,
                    "JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: fileIndex %u type %u id %x",previous,
                    static_cast<unsigned>(resources[previous].type),resources[previous].id);
                return finish(46,line);
            }
            char line[124];std::snprintf(line,sizeof line,
                "JET2_SYNTHETIC_TITLE_FULL_PRELOAD FILE %u type %u id %x",previous,
                static_cast<unsigned>(resources[previous].type),resources[previous].id);
            jet2_core_log(line);previous=now;
        }
        if(!current){
            if(previous!=count||!all_resources())return finish(47,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: early retirement");
            auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
            if(!fm)return finish(48,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: no file manager");
            if(fm->readPending){
                // Solo la nuova lettura del costruttore cache può essere iniziata
                // dopo la rimozione naturale del loader: nessuna risorsa preload.
                for(auto r:resources)if(fm->currentFileType==r.type&&fm->currentFileId==r.id)
                    return finish(49,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: preload read pending");
            }
            auto* sound=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
            if(!bank(sound,52,41)||!bank(sound,50,31))
                return finish(50,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: actual SE52/50");
            if(!cache_matches()||!check_loaded_index(11))
                return finish(51,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: native mark output/texture");
            jet2_core_log("JET2_SYNTHETIC_TITLE_FULL_PRELOAD MARKS: exact 2 MiB cache, two distinct native fixed-key 1024x1024 textures");
            jet2_core_log("JET2_SYNTHETIC_TITLE_FULL_PRELOAD BANKS: 41+31 real PCM entries, loader naturally retired");
            return finish(0,nullptr);
        }
        Sleep(1);
    }
    return finish(52,"JET2_SYNTHETIC_TITLE_FULL_PRELOAD FAIL: preload timeout");
}
#endif
// CFileLoader avanza da indice0 a indice1 soltanto dopo FileCheck(TITLE).
// Non invochiamo direttamente reader, non cambiamo indici e non carichiamo
// la missione demo successiva: il prossimo tick appartiene a un altro gate.
static int check_title(CActSequence* seq,CLogoScreen* screen) {
    auto* loader=static_cast<CFileLoader*>(g_lpActMan->GetAction(eACTID_FILELOADER));
    if(!loader||loader->fileIndex!=0||loader->cancelRequested)
        return finish(30,"JET2_SYNTHETIC_TITLE FAIL: first loader state");
    for(unsigned tick=0;tick<240;++tick) {
        g_lpActMan->ActionExec();
        if(g_lpActMan->m_bFatal||seq->m_NextMethod!=eSEQUENCE_WaitDestructLogos||
           g_lpActMan->GetAction(eACTID_LOGOS)!=screen||
           g_lpActMan->GetAction(eACTID_FILELOADER)!=loader||loader->cancelRequested||
           loader->fileIndex>1)
            return finish(31,"JET2_SYNTHETIC_TITLE FAIL: scheduler or loader transition");
        if(loader->fileIndex==1) {
            if(loader->loadState!=0||!FileCheck(eFILETYPE_TITLE,0))
                return finish(32,"JET2_SYNTHETIC_TITLE FAIL: title publication");
            auto* title=static_cast<TitleFile*>(FileGet(eFILETYPE_TITLE,0,0,0));
            auto* demo=static_cast<LoadedDemo*>(FileGet(eFILETYPE_TITLE,0,1,0));
            if(!title||!title->loaded||title->modelCount!=7||!title->models||
               title->partTexturesCount!=7||!title->partTextures||
               title->textureCount!=1||!title->textures||title->textures[0]!=0xD1000009||
               title->motionCount!=1||!title->motions||!title->motions[0]||
               title->motions[0]->frames!=2||title->motions[0]->bones!=1)
                return finish(33,"JET2_SYNTHETIC_TITLE FAIL: native table counts");
            for(unsigned i=0;i<7;++i) {
                auto* m=title->models[i];
                if(!m||m->matrixCount!=1||!m->meshes||!m->meshes[0].entry||
                   !m->entryList||title->partTextures[i]||m->partTextures)
                    return finish(34,"JET2_SYNTHETIC_TITLE FAIL: model binding");
            }
            const int slot=g_textureSlots.getTexIndex(title->textures[0]);
            if(slot<0||slot>=g_textureCount||!g_textures||!g_textures[slot])
                return finish(35,"JET2_SYNTHETIC_TITLE FAIL: texture slot");
            D3DSURFACE_DESC d{};
            D3DTexture_GetLevelDesc(g_textures[slot],0,&d);
            if(d.Width!=4||d.Height!=4)
                return finish(36,"JET2_SYNTHETIC_TITLE FAIL: texture extent");
            jet2_core_log("JET2_SYNTHETIC_TITLE TABLES: seven native model meshes, BC1 texture and two-frame motion");
            if(!demo||!demo->file||demo->count!=1||demo->missionCode!=0x5A||
               demo->charIds[0]!=1||demo->charIds[1]||demo->charIds[2]||demo->charIds[3]||
               !demo->entries||demo->entries[0].frames!=60||
               !demo->entries[0].players[0]||demo->entries[0].players[1]||
               demo->entries[0].players[2]||demo->entries[0].players[3]||
               demo->entries[0].cameraCount!=1||!demo->entries[0].cameras)
                return finish(37,"JET2_SYNTHETIC_TITLE FAIL: demo registration");
            const auto& camera=demo->entries[0].cameras[0];
            if(camera.frames!=60||camera.mode!=4||camera.keys||
               camera.pose.eye.x!=0.0f||camera.pose.eye.y!=3.0f||camera.pose.eye.z!=-6.0f)
                return finish(38,"JET2_SYNTHETIC_TITLE FAIL: native demo camera");
            jet2_core_log("JET2_SYNTHETIC_TITLE DEMO: mission 0x5A, 60 frames, native camera, CFileLoader index1");
#ifdef JET2_SYNTHETIC_TITLE_FULL_PRELOAD
            return check_full_preload(seq,screen,loader);
#else
            return finish(0,nullptr);
#endif
        }
        Sleep(1);
    }
    return finish(39,"JET2_SYNTHETIC_TITLE FAIL: first preload timeout");
}
#endif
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
#ifdef JET2_SYNTHETIC_TITLE
            return check_title(seq,screen);
#else
            return finish(0,nullptr);
#endif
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
