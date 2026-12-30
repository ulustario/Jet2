#pragma once
// Gate esclusivo: nessun modello o draw finto. Usa l'azione CStage
// originale creata da CMission::CreateStage e il draw list stock fase 0.
#include "JSRF/Mission/CMission.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Stage/CStageRegions.hpp"
#include "JSRF/Core/CBatchBuffer.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "MUSASHI/MMatrix.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
extern "C" bool Jet2EnableStageCapture();
extern "C" std::uint64_t Jet2StageCaptureSerial();
extern "C" bool Jet2ReadStageCapture(std::uint64_t,void*,size_t);
extern "C" void HostEndScene();
extern "C" void jet2_core_log(const char*);
extern BOOL g_lighting,g_alphaBlendEnabled,g_fogEnable;
extern DWORD g_specularEnable;
extern DWORD g_textureOps[4];
extern int g_texIndexPerStage[4];
extern int g_texIndex;

namespace jet2_stage_frame {
constexpr UINT W=640,H=480,bytes=W*H*4;
constexpr DWORD stageFlags=0x20810C;
inline bool file_ppm(const char* path,const unsigned char* pixels) {
    FILE* f=std::fopen(path,"wb");if(!f)return false;
    bool ok=std::fprintf(f,"P6\n640 480\n255\n")>0;
    for(UINT y=0;y<H&&ok;++y) {
        unsigned char row[W*3];
        for(UINT x=0;x<W;++x){auto* p=pixels+(y*W+x)*4;row[3*x]=p[2];row[3*x+1]=p[1];row[3*x+2]=p[0];}
        ok=std::fwrite(row,1,sizeof row,f)==sizeof row;
    }
    return std::fclose(f)==0&&ok;
}
inline bool oracle(const unsigned char* p,bool visible) {
    UINT checked=0,errors=0,red=0,green=0;
    for(UINT y=0;y<H;++y)for(UINT x=0;x<W;++x) {
        const auto* v=p+(y*W+x)*4;
        bool left=x>=164&&x<276&&y>=184&&y<296;
        bool right=x>=364&&x<476&&y>=184&&y<296;
        // Margine 4 pixel, fissato prima del target, per rounding half
        // pixel/proiezione originale. Tutto il resto si controlla.
        bool edge=((x>=156&&x<284)||(x>=356&&x<484))&&y>=176&&y<304&&!left&&!right;
        if(visible&&edge)continue;
        int b=0,g=0,r=0;if(visible&&left)r=255;if(visible&&right)g=255;
        const int expected[3]{b,g,r};
        ++checked;
        if(v[2]>=247&&v[1]<=8&&v[0]<=8)++red;
        if(v[1]>=247&&v[2]<=8&&v[0]<=8)++green;
        for(unsigned c=0;c<3;++c)if(std::abs(int(v[c])-expected[c])>8){++errors;break;}
    }
    char log[160];std::snprintf(log,sizeof log,"JET2_STAGE_FRAME PIXELS visible=%u checked=%u errors=%u red=%u green=%u",unsigned(visible),checked,errors,red,green);
    jet2_core_log(log);
    return !errors&&(!visible||(red>=112*112&&green>=112*112));
}
inline bool frame(bool visible,std::uint64_t expected,unsigned char* pixels) {
    auto* gl=g_pMGameGLInterface;
    if(!gl||gl->setRenderTargetFromArray(-1)<0)return false;
    g_texIndex=-1;
    gl->setClearColour(0xff000000);if(gl->setViewport(nullptr)<0)return false;
    gl->clear(0xffffffff);
    for(UINT n=0;n<4;++n) {g_texIndexPerStage[n]=-1;if(gl->setTextureByIndex(n,-1)<0||gl->setTexCoordIndex(n,n)<0)return false;}
    if(gl->setTextureOps(0,2)<0||gl->setTextureOps(1,2)<0||gl->setTextureOps(2,0)<0||
       gl->setTextureOps(3,0)<0||gl->SetCullMode(0)<0||
       gl->setAlphaBlendEnabled(FALSE)<0||gl->setSpecularEnable(FALSE)<0||gl->setFogEnable(FALSE)<0||
       gl->setLighting(FALSE)<0||gl->SetDepthWriteEnable(TRUE)<0||gl->SetDepthFunc(0x203)<0)return false;
    g_textureOps[0]=g_textureOps[1]=2;g_textureOps[2]=g_textureOps[3]=0;
    g_alphaBlendEnabled=g_specularEnable=g_fogEnable=g_lighting=FALSE;
    // Camera fixture: vere API originali di vista, nessun attore camera
    // artificiale o player. Eye e prospettiva identici in entrambi i frame.
    IdentityMatrix();float eye[3]{0,0,-4},to[3]{0,0,0};
    if(gl->SetProjection(0x4000,1.5f,5000.f)<0)return false;
    LookAt(eye,to,0);
    D3DVECTOR sample=visible?D3DVECTOR{0,0,-4}:D3DVECTOR{11,0,0};
    g_stageRegions.UpdateVisibleRegions(&sample);
    if((g_stageRegions.IsVisible(0)!=0)!=visible)return false;
    const UINT objectsBefore=g_objectCount;
    SGraphicsPerformanceCounters before{},after{};
    gl->getPerfCounters(&before);
    if(gl->BeginScene()<0)return false;
    // Stesso entrypoint del renderer originale; filtro restringe gli attori
    // al CStage realmente nella draw list, fase 0. No invocazione CModel
    // o D3D draw diretta del test.
    g_lpActMan->drawOnePass(static_cast<eACTFLAG>(4),0,-1,static_cast<eACTFLAG>(stageFlags),1,eACTFLAG_NONE,eACTFLAG_NONE);
    HostEndScene();
    if(gl->EndScene()<0)return false;
    gl->getPerfCounters(&after);
    const UINT objects=g_objectCount-objectsBefore,triangles=after.frameTriangleCnt-before.frameTriangleCnt,draws=after.drawCallCount-before.drawCallCount;
    char log[160];std::snprintf(log,sizeof log,"JET2_STAGE_FRAME DRAW visible=%u objects=%u triangles=%u draws=%u",unsigned(visible),objects,triangles,draws);
    jet2_core_log(log);
    if(gl->swapDefault()<0||Jet2StageCaptureSerial()!=expected||!Jet2ReadStageCapture(expected,pixels,bytes))return false;
    // Conserva diagnostica anche se oracle fallisce.
    const bool written=file_ppm(visible?"game:/jet2_stage_visible.ppm":"game:/jet2_stage_hidden.ppm",pixels);
    const bool valid=oracle(pixels,visible);
    return written&&valid&&objects==(visible?2u:0u)&&triangles==(visible?4u:0u)&&draws==(visible?2u:0u);
}
}
inline bool Jet2CheckStageFrame(CMission* m,StageBin* stage) {
    using namespace jet2_stage_frame;
    if(!m||m->setupProgress!=3||!stage||m->stageFile!=stage||Jet2StageCaptureSerial()!=0)return false;
    UINT stageActors=0;
    for(auto* a=g_lpActMan->m_lpDrawRoot;a;a=a->m_lpDrawNext) {
        auto* base=static_cast<CActBase*>(a);
        if((DWORD(base->m_ActFlag)&stageFlags)==stageFlags&&(base->m_dwDrawChildMask&1)) {
            if(base->getParentAction()!=m||base->m_ActID!=eACTID_NOTINDEXED)return false;
            ++stageActors;
        }
    }
    if(stageActors!=1)return false;
    // Verifica ownership reale delle due texture importate dal loader stage.
    for(UINT i=0;i<2;++i){
        const int slot=g_textureSlots.getTexIndex(0xD2000001+i);
        if(slot<0||UINT(slot)>=g_textureCount||!g_textures||!g_textures[slot])return false;
        D3DSURFACE_DESC d{};D3DTexture_GetLevelDesc(g_textures[slot],0,&d);
        if(d.Width!=4||d.Height!=4)return false;
    }
    auto* pixels=static_cast<unsigned char*>(std::malloc(bytes));if(!pixels)return false;
    const bool visible=frame(true,1,pixels);
    // Eseguire anche il controllo hidden quando il primo oracle fallisce,
    // ma solo se il frame 1 e' stato realmente presentato.
    const bool hidden=Jet2StageCaptureSerial()==1&&frame(false,2,pixels);
    std::free(pixels);
    return visible&&hidden;
}
