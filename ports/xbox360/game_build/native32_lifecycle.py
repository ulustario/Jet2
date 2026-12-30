"""Ownership del bootstrap nativo. Applicare dopo native32_core, solo PPC32."""
from native32_math import one


def apply_lifecycle_fixups(rel,data):
    if rel not in ("JSRF/Musashi.cpp","JSRF/Event/ActMan.cpp","JSRF/Jet2.cpp","JSRF/Mission/CMission.cpp"):
        return data
    text=data.decode("latin-1").replace("\r\n","\n")
    if rel == "JSRF/Musashi.cpp":
        text=one(text,'#include "CMusashi.hpp"',
            '''#include "CMusashi.hpp"
#include "../MUSASHI/CQuadBatch.hpp"
#include "../MUSASHI/CVertexShader.hpp"
#include "../MUSASHI/CPixelShader.hpp"
#include "../MUSASHI/Curves.hpp"

extern "C" void jet2_core_log(const char*);
extern "C" bool HostShutdownAudio();
extern "C" bool HostShutdownRendererWorkers();
extern "C" void KernelDrainEndedThreads();
extern "C" unsigned KernelPendingThreadJoins();
extern "C" unsigned KernelActiveThreads();
extern "C" void KernelFileHandleStats(unsigned*,unsigned*,unsigned*);
static bool s_lifecycle_clean = true;
static unsigned s_lifecycle_active=0,s_lifecycle_pending=0;
static unsigned s_lifecycle_files=0,s_lifecycle_fds=0,s_lifecycle_close_errors=0;
extern "C" int Jet2LifecycleClean() { return s_lifecycle_clean ? 1 : 0; }
extern "C" void Jet2LifecycleFault(const char* reason) {
    s_lifecycle_clean=false;
    jet2_core_log(reason);
}''')
        text=one(text,"CMusashi::CMusashi() {",
            '''CMusashi::CMusashi() {
    s_lifecycle_clean=true;
    KernelDrainEndedThreads();
    s_lifecycle_active=KernelActiveThreads();s_lifecycle_pending=KernelPendingThreadJoins();
    KernelFileHandleStats(&s_lifecycle_files,&s_lifecycle_fds,&s_lifecycle_close_errors);
    this->buffer=nullptr;
    memset(this->modelShaders,0,sizeof(this->modelShaders));
    memset(this->modelOutlineShaders,0,sizeof(this->modelOutlineShaders));
    memset(this->gizaShaders,0,sizeof(this->gizaShaders));
    memset(this->layeredShaders,0,sizeof(this->layeredShaders));
    memset(this->layeredOutlineShaders,0,sizeof(this->layeredOutlineShaders));
    memset(this->paintShaders,0,sizeof(this->paintShaders));
    memset(this->paintOutlineShaders,0,sizeof(this->paintOutlineShaders));
    memset(this->shadowShaders,0,sizeof(this->shadowShaders));
    memset(this->plainShaders,0,sizeof(this->plainShaders));
    memset(this->pixelShaders,0,sizeof(this->pixelShaders));
    this->batchShader=this->shockRingShader=nullptr;
    memset(this->controllers,0,sizeof(this->controllers));''')
        old='''CMusashi::~CMusashi() {
\tShutdownAdx();
\tif (g_soundSystem) {
\t\twhile (g_soundSystem->Release()) {}
\t\tg_soundSystem = NULL;
\t}
\tif (g_drawFactory) {
\t\twhile (g_drawFactory->Release()) {}
\t\tg_drawFactory = NULL;
\t}
\tif (g_pMGameGLInterface) {
\t\twhile (g_pMGameGLInterface->Release()) {}
\t\tg_pMGameGLInterface = NULL;
\t}
\tMMatrix_Uninitialize();
\tUninitializeSinCos();
}'''
        new='''CMusashi::~CMusashi() {
    // Ogni riferimento acquisito da Init ha un solo Release. I figli
    // si staccano dalle registry prima della distruzione dei loro owner.
    auto drop=[](auto*& ptr,const char* name) {
        if(ptr) {
            if(ptr->Release()!=0) Jet2LifecycleFault(name);
            ptr=nullptr;
        }
    };
    drop(this->buffer,"JSRF SHUTDOWN: vertex buffer still referenced");
    // Il provider ADX nativo rende ShutdownAdx idempotente anche prima di StartADX.
    ShutdownAdx();
    drop(g_soundSystem,"JSRF SHUTDOWN: sound system still referenced");
    // Il mixer e il thread di query appartengono al provider host: join
    // prima di distruggere le restanti risorse e verificare i contatori.
    if(!HostShutdownAudio()) {
        Jet2LifecycleFault("JSRF SHUTDOWN: audio worker teardown failed");
        return; // il worker non e' confermato fermo: non liberare altro
    }
    // Ora nessun worker audio usa più il pacing; fermare i worker grafici prima dei loro riferimenti.
    if(!HostShutdownRendererWorkers()) {
        Jet2LifecycleFault("JSRF SHUTDOWN: renderer worker teardown failed");
        return;
    }
    drop(g_gammaRamp,"JSRF SHUTDOWN: gamma ramp still referenced");
    for(auto*& p:this->pixelShaders) drop(p,"JSRF SHUTDOWN: pixel shader still referenced");
    drop(this->shockRingShader,"JSRF SHUTDOWN: shock shader still referenced");
    drop(this->batchShader,"JSRF SHUTDOWN: batch shader still referenced");
    for(auto*& p:this->plainShaders) drop(p,"JSRF SHUTDOWN: plain shader still referenced");
    for(auto& row:this->gizaShaders) for(auto*& p:row) drop(p,"JSRF SHUTDOWN: giza shader still referenced");
    for(unsigned i=4;i>0;--i) {
        unsigned n=i-1;
        drop(this->shadowShaders[n],"JSRF SHUTDOWN: shadow shader still referenced");
        drop(this->paintOutlineShaders[n],"JSRF SHUTDOWN: paint outline shader still referenced");
        drop(this->layeredOutlineShaders[n],"JSRF SHUTDOWN: layered outline shader still referenced");
        drop(this->modelOutlineShaders[n],"JSRF SHUTDOWN: model outline shader still referenced");
        for(unsigned j=9;j>0;--j) {
            unsigned k=j-1;
            drop(this->paintShaders[n][k],"JSRF SHUTDOWN: paint shader still referenced");
            drop(this->layeredShaders[n][k],"JSRF SHUTDOWN: layered shader still referenced");
            drop(this->modelShaders[n][k],"JSRF SHUTDOWN: model shader still referenced");
        }
    }
    drop(g_quadBatch,"JSRF SHUTDOWN: quad batch still referenced");
    drop(g_drawFactory,"JSRF SHUTDOWN: draw factory still referenced");
    drop(g_lpTimesNewRoman,"JSRF SHUTDOWN: font still referenced");
    drop(g_inputManager,"JSRF SHUTDOWN: input manager still referenced");
    // NULL ripristina il callback contatore; il sentinel -1 lo rimuove.
    if(g_pMGameGLInterface)setVBlankCallback((D3DVBLANKCALLBACK)-1);
    drop(g_pMGameGLInterface,"JSRF SHUTDOWN: graphics still referenced");
    MMatrix_Uninitialize();
    UninitializeSinCos();
    KernelDrainEndedThreads();
    if(KernelPendingThreadJoins()!=s_lifecycle_pending)Jet2LifecycleFault("JSRF SHUTDOWN: native thread join pending");
    if(KernelActiveThreads()!=s_lifecycle_active)Jet2LifecycleFault("JSRF SHUTDOWN: native thread still active");
    unsigned files=0,fds=0,closeErrors=0;
    KernelFileHandleStats(&files,&fds,&closeErrors);
    if(files!=s_lifecycle_files||fds!=s_lifecycle_fds||closeErrors!=s_lifecycle_close_errors)
        Jet2LifecycleFault("JSRF SHUTDOWN: native file ownership not balanced");
    jet2_core_log(s_lifecycle_clean?"JSRF SHUTDOWN: services released":"JSRF SHUTDOWN: incomplete ownership");
}'''
        text=one(text,old,new)
        text=one(text,"    this->CreateShaders();",
            '''    this->CreateShaders();
    bool shadersReady=this->batchShader&&this->shockRingShader;
    for(auto* p:this->pixelShaders) shadersReady=shadersReady&&(p!=nullptr);
    for(auto* p:this->plainShaders) shadersReady=shadersReady&&(p!=nullptr);
    for(auto& row:this->gizaShaders) for(auto* p:row) shadersReady=shadersReady&&(p!=nullptr);
    for(unsigned i=0;i<4;i++){
        shadersReady=shadersReady&&this->shadowShaders[i]&&this->paintOutlineShaders[i]&&
                     this->layeredOutlineShaders[i]&&this->modelOutlineShaders[i];
        for(unsigned j=0;j<9;j++)
            shadersReady=shadersReady&&this->paintShaders[i][j]&&this->layeredShaders[i][j]&&this->modelShaders[i][j];
    }
    if(!shadersReady){jet2_core_log("JSRF BOOT: required shader creation failed");return E_FAIL;}''')
        text=one(text,'    if (res < 0 || !data) { jet2_core_log("JSRF BOOT: vertex buffer lock failed"); return res < 0 ? res : E_FAIL; }',
            '''    if (res < 0 || !data) {
        if(res>=0) this->buffer->UnlockVertices();
        jet2_core_log("JSRF BOOT: vertex buffer lock failed");
        return res < 0 ? res : E_FAIL;
    }''')
        text=one(text,'    this->buffer->UnlockVertices();\n    jet2_core_log("JSRF BOOT: initial services ready");',
            '    res=this->buffer->UnlockVertices();\n    if(res<0){jet2_core_log("JSRF BOOT: vertex buffer unlock failed");return res;}\n    jet2_core_log("JSRF BOOT: initial services ready");')
    elif rel=="JSRF/Event/ActMan.cpp":
        text=one(text,"CActMan::CActMan(unsigned * instance, unsigned window) {",
            '''extern "C" void Jet2LifecycleFault(const char*);
extern "C" void jet2_core_log(const char*);
void freeCurrentFile();

CActMan::CActMan(unsigned * instance, unsigned window) {
    this->m_renderTargetKey0=0xffffffffu;
    this->m_renderTargetKey1=0xffffffffu;''')
        text=one(text,"\tthis->m_renderTargetKey0 = g_textureSlots.CreateRenderTargetKey(0x200);\n\tthis->m_renderTargetKey1 = g_textureSlots.CreateRenderTargetKey(0x80);",
            '''    this->m_renderTargetKey0 = g_textureSlots.CreateRenderTargetKey(0x200);
    if(this->m_renderTargetKey0==0xffffffffu){
        this->m_InitState=E_FAIL;jet2_core_log("JSRF BOOT: first render target failed");return;
    }
    this->m_renderTargetKey1 = g_textureSlots.CreateRenderTargetKey(0x80);
    if(this->m_renderTargetKey1==0xffffffffu){
        this->m_InitState=E_FAIL;jet2_core_log("JSRF BOOT: second render target failed");return;
    }''')
        old='''CActMan::~CActMan() {
\tif (this->m_InitState >= 0) {
\t\tg_textureSlots.ReleaseTexture(m_renderTargetKey0);
\t\tg_textureSlots.ReleaseTexture(m_renderTargetKey1);
\t}

\tif (m_lpActExecRoot) delete m_lpActExecRoot;
\tif (g_lpMusashi) delete g_lpMusashi;
}'''
        new='''CActMan::~CActMan() {
    if(m_lpActExecRoot){
        // CActRoot non libera i figli nel distruttore originale. Conservare
        // manager di file e suono mentre vengono distrutti sequenza e figli.
        CActBase* root=m_lpActExecRoot;
        auto manager=[&](eACTID id)->CActBase* {
            for(auto* p=root->m_lpChild;p;p=p->m_lpSiblingNext)
                if(p->m_ActID==id)return p;
            return nullptr;
        };
        auto* sequence=manager(eACTID_ACTSEQUENCE);
        auto* files=manager(eACTID_FILEMANAGER);
        auto* sound=manager(eACTID_SOUNDMANAGER);
        auto* adx=manager(eACTID_ADXSTREAMMANAGER);
        if(files&&GetAction(eACTID_FILEMANAGER)==files)freeCurrentFile();
        auto erase=[&](CActBase* subtree){
            if(!subtree)return;
            for(;;){
                auto* leaf=subtree;
                while(leaf->m_lpChild)leaf=leaf->m_lpChild;
                const bool done=leaf==subtree;
                if(!(leaf->m_ActFlag&eACTFLAG_DELETE))DeleteDrawList(leaf);
                const int id=(int)leaf->m_ActID;
                if(id>=0&&id<ACTID_CNT&&m_lpActTbl[id]==leaf)m_lpActTbl[id]=nullptr;
                delete leaf; // il distruttore originale aggiorna parent e siblings
                if(done)break;
            }
        };
        erase(sequence);
        for(auto* p=root->m_lpChild;p;){
            auto* next=p->m_lpSiblingNext;
            if(p!=files&&p!=sound&&p!=adx)erase(p);
            p=next;
        }
        erase(adx);erase(sound);erase(files);
        while(m_lpActExecRoot)erase(m_lpActExecRoot);
        if(m_dwActCount!=0)Jet2LifecycleFault("JSRF SHUTDOWN: action tree not drained");
    }
    if(g_pMGameGLInterface){
        if(m_renderTargetKey1!=0xffffffffu)g_textureSlots.ReleaseTexture(m_renderTargetKey1);
        if(m_renderTargetKey0!=0xffffffffu)g_textureSlots.ReleaseTexture(m_renderTargetKey0);
    }
    m_renderTargetKey0=m_renderTargetKey1=0xffffffffu;
    if(g_lpMusashi){delete g_lpMusashi;g_lpMusashi=nullptr;}
}'''
        text=one(text,old,new)
        text=one(text,"if (0 <= ActID && this->m_lpActTbl[ActID] != NULL)","if (0 <= ActID && ActID < eACTID_CNT && this->m_lpActTbl[ActID] != NULL)")
        text=one(text,"return 0 <= ActID ? this->m_lpActTbl[ActID] : NULL;","return 0 <= ActID && ActID < eACTID_CNT ? this->m_lpActTbl[ActID] : NULL;")
        text=one(text,"if (Min <= Max) do","if (Min < 0 || Max >= eACTID_CNT) return -1;\n\tif (Min <= Max) do")
        text=one(text,"return this->m_lpActTbl[ActID] == NULL;","return 0 <= ActID && ActID < eACTID_CNT && this->m_lpActTbl[ActID] == NULL;")
    elif rel=="JSRF/Mission/CMission.cpp":
        # La lista Resource e' un buffer privato della missione, non la
        # registry CResourceManager. Esiste gia' prima di CreateStage.
        text=one(text,"\tsetupProgress = 0;\n\tthis->idDigits34",
            """\tsetupProgress = 0;
    resources=nullptr;
    resourceCnt=resourcePendingIndex=0;
    resourceLoading=0;
    bin=nullptr;
    stageId=0xffffffffu;
    stageFile=nullptr;
\tthis->idDigits34""")
        text=one(text,"\tFreeBinData();\n\tg_stageRegions.SetVisuals(NULL);",
            """\tFreeBinData();
    // Il buffer e' stato creato via operator new, anche se la missione
    // viene interrotta prima di CreateStage. I file registrati sono
    // separati e rimangono gestiti dal normale percorso FreeResource.
    if(resources)operator delete(resources);
    resources=nullptr;
    resourceCnt=resourcePendingIndex=0;
    resourceLoading=0;
\tg_stageRegions.SetVisuals(NULL);""")
        text=one(text,"if (next->stageId != stageId) {\n\t\t\t\tg_ResourceManager.FreeResource(eFILETYPE_STAGE1, stageId);",
            "if (stageId != 0xffffffffu && next->stageId != stageId) {\n\t\t\t\tg_ResourceManager.FreeResource(eFILETYPE_STAGE1, stageId);")
        text=one(text,"if (keepStage == 0) {\n\t\t\t\tg_ResourceManager.FreeResource(eFILETYPE_STAGE1, stageId);",
            "if (stageId != 0xffffffffu && keepStage == 0) {\n\t\t\t\tg_ResourceManager.FreeResource(eFILETYPE_STAGE1, stageId);")
        text=one(text,"\tif (resources != NULL) {\n\t\tdelete resources;\n\t\tresources = NULL;\n\t}",
            """    // Stesso ownership del distruttore: dopo la creazione normale
    // nessun secondo rilascio del buffer e' necessario.
    if(resources)operator delete(resources);
    resources=nullptr;
    resourceCnt=resourcePendingIndex=0;
    resourceLoading=0;""")
    elif rel=="JSRF/Jet2.cpp":
        text=one(text,"extern CActMan * g_lpActMan;","extern CActMan * g_lpActMan;\nextern \"C\" int Jet2LifecycleClean();")
        text=one(text,"int main(void) {",'''#include "native_boot_media.hpp"
int main(void) {
    if(int status=jet2::xbox360::check_boot_media())return status;''')
        text=one(text,"\treturn result;","\treturn Jet2LifecycleClean() ? result : -1;")
    return text.encode("latin-1")
