// Prova reale di CActMan/CMusashi fino alla fine del costruttore.
// Non entra in CActRoot, RunFrame o Present e non usa risorse del gioco.
#include "JSRF/Event/Action.hpp"
#include "JSRF/CMusashi.hpp"
#include "JSRF/Musashi.hpp"
#include "JSRF/Core/CTextureSlots.hpp"
#include "MUSASHI/MGameGL.hpp"
#include "MUSASHI/CDrawFactory.hpp"
#include <cstdio>
extern "C" void jet2_core_log(const char*);
extern "C" int Jet2LifecycleClean();

static int bad(const char* reason,int code) {
    jet2_core_log(reason);
    return code;
}
static bool texture_size(int index,UINT size) {
    if(index<0 || index>=g_textureCount || !g_textures || !g_textures[index]) return false;
    D3DSURFACE_DESC d{};
    D3DTexture_GetLevelDesc(g_textures[index],0,&d);
    return d.Width==size && d.Height==size;
}
static bool rejects(char* path) {
    CMGameGLFont* font=nullptr;
    HRESULT hr=g_pMGameGLInterface->CreateFont(-1,path,2,&font);
    if(font) { font->Release(); return false; }
    return hr<0;
}
int main() {
    // Identico ingresso del main stock, ma termina prima dell'albero di azioni.
    g_lpActMan=new CActMan(nullptr,0);
    if(!g_lpActMan || g_lpActMan->m_InitState<0)
        return bad("JET2_SYNTHETIC_BOOT FAIL: constructor",1);
    auto* m=g_lpMusashi;
    if(!m || !g_pMGameGLInterface || !g_drawFactory || !g_quadBatch ||
        !g_gammaRamp || !g_inputManager || !g_soundSystem || !m->buffer)
        return bad("JET2_SYNTHETIC_BOOT FAIL: real services",2);
    auto* font=g_lpTimesNewRoman;
    if(!font || !font->glyphs || font->glyphs[13].u!=10.0f/127 ||
        font->glyphs[13].v!=16.0f/127 || font->glyphs[13].width!=7 ||
        font->glyphs[13].unused_0x0C!=0xB007000D ||
        !texture_size(font->textureIndex,128))
        return bad("JET2_SYNTHETIC_BOOT FAIL: font loader or native glyphs",3);
    const int tex0=g_textureSlots.getTexIndex(g_lpActMan->m_renderTargetKey0);
    const int tex1=g_textureSlots.getTexIndex(g_lpActMan->m_renderTargetKey1);
    if(tex0==tex1 || !texture_size(tex0,512) || !texture_size(tex1,128))
        return bad("JET2_SYNTHETIC_BOOT FAIL: render targets",4);
    unsigned vs=0,ps=0;
    for(unsigned i=0;i<4;i++) {
        for(unsigned j=0;j<9;j++)
            vs+=(m->modelShaders[i][j]!=nullptr)+(m->layeredShaders[i][j]!=nullptr)+(m->paintShaders[i][j]!=nullptr);
        vs+=(m->modelOutlineShaders[i]!=nullptr)+(m->layeredOutlineShaders[i]!=nullptr)+
            (m->paintOutlineShaders[i]!=nullptr)+(m->shadowShaders[i]!=nullptr);
    }
    for(auto& row:m->gizaShaders) for(auto* p:row) vs+=p!=nullptr;
    for(auto* p:m->plainShaders)vs+=p!=nullptr;
    vs+=(m->batchShader!=nullptr)+(m->shockRingShader!=nullptr);
    for(auto* p:m->pixelShaders)ps+=p!=nullptr;
    char summary[120];
    std::snprintf(summary,sizeof summary,"JET2_SYNTHETIC_BOOT shader objects VS=%u/153 PS=%u/11",vs,ps);
    jet2_core_log(summary);
    if(vs!=153 || ps!=11) return bad("JET2_SYNTHETIC_BOOT FAIL: shader objects",5);
    char shortfile[]="D:\\Media\\Font\\SyntheticShort.bin";
    char invalid[]="D:\\Media\\Font\\SyntheticInvalid.bin";
    if(!rejects(shortfile) || !rejects(invalid))
        return bad("JET2_SYNTHETIC_BOOT FAIL: malformed font accepted",6);
    // Verifica anche teardown stock; nessun pass se hangs/crash.
    delete g_lpActMan; g_lpActMan=nullptr;
    if(!Jet2LifecycleClean()) return bad("JET2_SYNTHETIC_BOOT FAIL: shutdown ownership",7);
    jet2_core_log("JET2_SYNTHETIC_BOOT PASS: original constructor, font/RT, shader objects, native audio/input and shutdown");
    return 0;
}
