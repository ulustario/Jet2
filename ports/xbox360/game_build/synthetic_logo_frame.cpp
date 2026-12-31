// Gate della prima schermata originale: osserva la sequenza, non ne altera stati o tempi.
#include "JSRF/Event/Action.hpp"
#include "JSRF/Event/ActSequence.hpp"
#include "JSRF/Event/CFadeManager.hpp"
#include "JSRF/Menu/CLogoScreen.hpp"
#include "JSRF/Files/Files.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "native_boot_media.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" void jet2_core_log(const char*);
extern "C" int Jet2LifecycleClean();
extern "C" bool Jet2EnableStageCapture();
extern "C" std::uint64_t Jet2StageCaptureSerial();
extern "C" bool Jet2ReadStageCapture(std::uint64_t,void*,size_t);
extern "C" unsigned long HostFrameNumber();
unsigned long HostTicks();

namespace {
constexpr unsigned W=640,H=480,Bytes=W*H*4;
bool fixture() {
    constexpr char marker[]="JET2_LOGO_FRAME_FIXTURE_V1\n";
    FILE* f=std::fopen("game:/fixture/synthetic_logo_frame.id","rb");
    if(!f)return false;
    char data[sizeof marker]{};
    bool ok=std::fread(data,1,sizeof data,f)==sizeof(marker)-1
      &&!std::memcmp(data,marker,sizeof(marker)-1)&&!std::ferror(f);
    std::fclose(f);
    return ok&&!setenv("JSRF_DATA","game:/fixture",1)
             &&!setenv("JSRF_SAVE","game:/fixture/save",1);
}
int finish(int code,const char* msg) {
    if(code)jet2_core_log(msg);
    // Il gate termina durante il logo, prima del proprietario CTitleScreen.
    // Una lettura gia' pubblicata va liberata con il vero FileFree; una
    // lettura ancora pendente rimane di proprieta' di FileManager.
    if(g_lpActMan&&g_lpActMan->GetAction(eACTID_FILEMANAGER)&&FileCheck(eFILETYPE_TITLE,0)) {
        FileFree(eFILETYPE_TITLE,0);
        if(FileCheck(eFILETYPE_TITLE,0))code=40;
        else jet2_core_log("JET2_LOGO_FRAME RELEASE: actual title FileFree");
    }
    delete g_lpActMan; g_lpActMan=nullptr;
    if(!Jet2LifecycleClean()){jet2_core_log("JET2_LOGO_FRAME FAIL: shutdown ownership");return 90;}
    if(!code){
#ifdef JET2_LOGO_MIDFADE_ONLY
        jet2_core_log("JET2_LOGO_MIDFADE PASS: original RunFrame, fade, textured quad, clean shutdown");
#else
        jet2_core_log("JET2_LOGO_FRAME PASS: original RunFrame, fade, textured quad, sustained logo, clean shutdown");
#endif
    }
    return code;
}
bool textures(const CLogoScreen* logo) {
    if(!logo->quads||!FileCheck(eFILETYPE_LOGO,0)||logo->logosTexKey!=int(0xD1000007u)
       ||logo->legalTexKey!=int(0xD1000008u))return false;
    int slot[2];
    for(unsigned i=0;i<2;++i){
        auto key=static_cast<DWORD>(reinterpret_cast<uintptr_t>(FileGet(eFILETYPE_LOGO,i,0,0)));
        if(key!=0xD1000007u+i)return false;
        slot[i]=g_textureSlots.getTexIndex(key);
        if(slot[i]<0||slot[i]>=g_textureCount||!g_textures||!g_textures[slot[i]])return false;
        D3DSURFACE_DESC d{};
        D3DTexture_GetLevelDesc(g_textures[slot[i]],0,&d);
        if(d.Width!=4||d.Height!=4)return false;
    }
    return slot[0]!=slot[1];
}
bool capture(const char* label,const char* ppm,unsigned alpha,bool japanese,std::uint64_t serial) {
    auto* p=static_cast<unsigned char*>(std::malloc(Bytes));
    if(!p)return false;
    bool ok=Jet2ReadStageCapture(serial,p,Bytes);
    unsigned checked=0,errors=0;
    if(ok){
        // Originale CLogoScreen: EN [160,478)x[165,311), JA [160,476)x[163,318).
        // Tessitura BC1 rosso pieno, fondo nero; fade nero SRC_ALPHA.
        const int right=japanese?476:478, top=japanese?163:165,bottom=japanese?318:311;
        for(int y=0;y<int(H);++y)for(int x=0;x<int(W);++x){
            const bool inside=x>=164&&x<right-4&&y>=top+4&&y<bottom-4;
            const bool edge=x>=156&&x<right+4&&y>=top-4&&y<bottom+4&&!inside;
            if(edge)continue;
            const auto* v=p+(y*W+x)*4;
            const int red=inside?255-int(alpha):0;
            ++checked;
            if(std::abs(int(v[2])-red)>8||v[0]>8||v[1]>8)++errors;
        }
        FILE* f=std::fopen(ppm,"wb");
        if(!f)ok=false;
        else {
            ok=std::fprintf(f,"P6\n640 480\n255\n")>0;
            for(unsigned y=0;y<H&&ok;++y){
                unsigned char row[W*3];
                for(unsigned x=0;x<W;++x){auto* v=p+(y*W+x)*4;row[3*x]=v[2];row[3*x+1]=v[1];row[3*x+2]=v[0];}
                ok=std::fwrite(row,1,sizeof row,f)==sizeof row;
            }
            ok=std::fclose(f)==0&&ok;
        }
    }
    std::free(p);
    char line[180];
    std::snprintf(line,sizeof line,"JET2_LOGO_FRAME PIXELS %s alpha=%u ja=%u serial=%llu checked=%u errors=%u",
        label,alpha,unsigned(japanese),static_cast<unsigned long long>(serial),checked,errors);
    jet2_core_log(line);
    return ok&&checked>290000&&!errors;
}
}
int main() {
    if(!fixture()){jet2_core_log("JET2_LOGO_FRAME FAIL: fixture isolation");return 1;}
    if(int status=jet2::xbox360::check_boot_media())return status;
    if(!Jet2EnableStageCapture())return 2;
    g_lpActMan=new CActMan(nullptr,0);
    if(!g_lpActMan||g_lpActMan->m_InitState<0)return finish(3,"JET2_LOGO_FRAME FAIL: constructor");
    g_lpActMan->Init();
    auto* seq=static_cast<CActSequence*>(g_lpActMan->GetAction(eACTID_ACTSEQUENCE));
    auto* fade=static_cast<CFadeManager*>(g_lpActMan->GetAction(eACTID_FADEMANAGER));
    if(!seq||!fade||seq->m_NextMethod!=eSEQUENCE_Init)return finish(4,"JET2_LOGO_FRAME FAIL: Init");
    const auto firstTick=HostTicks();
    const auto firstFrame=HostFrameNumber();
    const auto firstCount=g_lpActMan->m_dwFrameCount;
    if(Jet2StageCaptureSerial())return finish(5,"JET2_LOGO_FRAME FAIL: stale capture");
    bool seen=false,mid=false;
    for(unsigned i=0;i<480;++i){
        const auto before=HostFrameNumber();
        g_lpActMan->RunFrame();
        if(g_lpActMan->m_bFatal||HostTicks()-firstTick!=i+1||g_lpActMan->m_dwFrameCount-firstCount!=i+1)
            return finish(6,"JET2_LOGO_FRAME FAIL: scheduler or counters");
        auto* logo=static_cast<CLogoScreen*>(g_lpActMan->GetAction(eACTID_LOGOS));
        if(!logo){
            if(seen)return finish(7,"JET2_LOGO_FRAME FAIL: logo ownership lost");
            continue;
        }
        if(seq->m_NextMethod!=eSEQUENCE_WaitDestructLogos||logo->m_lpParent!=seq||
           !g_lpActMan->m_bLogosStarted||logo->skipAttempted||logo->logoDisplayState>1)
            return finish(8,"JET2_LOGO_FRAME FAIL: original sequence / logo state");
        if(!seen){
            if(!textures(logo)||IsFileLoaderNotAllocated())return finish(9,"JET2_LOGO_FRAME FAIL: original texture/loader");
            seen=true; jet2_core_log("JET2_LOGO_FRAME ENTER: real registered CLogoScreen");
        }
        const unsigned alpha=fade->m_dwCurrentColour>>24;
        if(fade->m_dwCurrentColour&0xFFFFFFu)return finish(10,"JET2_LOGO_FRAME FAIL: nonblack fade");
        if(HostFrameNumber()==before)continue;
        const auto serial=Jet2StageCaptureSerial();
        if(!serial||serial!=HostFrameNumber()-firstFrame)return finish(11,"JET2_LOGO_FRAME FAIL: serial");
        const bool japanese=logo->language==eLANGUAGE_JA;
        if(!mid&&logo->logoDisplayState==0&&alpha>=96&&alpha<=160){
            if(!capture("fade","game:/jet2_logo_fade.ppm",alpha,japanese,serial))
                return finish(12,"JET2_LOGO_FRAME FAIL: fade pixels");
            mid=true;
#ifdef JET2_LOGO_MIDFADE_ONLY
            return finish(0,nullptr);
#endif
        }
        if(logo->logoDisplayState==1){
            if(!mid||alpha||!fade->m_bFadeOver)return finish(13,"JET2_LOGO_FRAME FAIL: sustained without genuine fade");
            if(!capture("sustained","game:/jet2_logo_sustained.ppm",0,japanese,serial))
                return finish(14,"JET2_LOGO_FRAME FAIL: sustained pixels");
            return finish(0,nullptr);
        }
    }
    return finish(15,"JET2_LOGO_FRAME FAIL: timeout (requires valid background preload fixture)");
}
