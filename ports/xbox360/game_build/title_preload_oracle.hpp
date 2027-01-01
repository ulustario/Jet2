// Oracle del preload integrale: nessuna modifica a scheduler, fileIndex o fade.
#pragma once
#include "JSRF/Files/FileManager.hpp"
#include "JSRF/Files/MissionDatFile.hpp"
#include "JSRF/Files/EnemyFile.hpp"
#include "JSRF/Files/CFileLoader.hpp"
#include "JSRF/Mission/CMission.hpp"
#include "JSRF/Mission/RacePathManager.hpp"
#include "JSRF/Core/CBatchBuffer.hpp"
#include "JSRF/Effect/ParticleParams.hpp"
namespace title_preload {
struct Resource {eFILETYPE type;UINT id;};
// CFileLoader.cpp: g_fileLoaderTypes e g_fileLoaderIds, non modificare runtime.
constexpr Resource resources[]={
    {eFILETYPE_TITLE,0},{eFILETYPE_MISSIONBIN,0x5A},{eFILETYPE_MISSIONDAT,0x5A},
    {eFILETYPE_MISC,0},{eFILETYPE_STAGEOBJ,1},{eFILETYPE_EFFECT,1},
    {eFILETYPE_PEOPLE,0},{eFILETYPE_CAROBJ,1},{eFILETYPE_STAGE1,0x10000},
    {eFILETYPE_STAGE2,0x10000},{eFILETYPE_MARKPRESSORTEX,0},{eFILETYPE_MARKDEFAULT,0}
};
constexpr unsigned count=sizeof resources/sizeof resources[0];
static_assert(count==12);
constexpr const char* press[2]={
    "game:/fixture/Media/Mark/PRESS/JSRF_TEXS_0.JTX",
    "game:/fixture/Media/Mark/PRESS/JSRF_TEXSx0.JTX"
};
constexpr const char* cached[2]={
    "game:/fixture/save/cache/Media/Mark/DEFAULT/JSRF_TEXS0.JTX",
    "game:/fixture/save/cache/Media/Mark/DEFAULT/JSRF_TEXS1.JTX"
};
static bool read_marker(const char* path,const char* marker,size_t len) {
    FILE* f=std::fopen(path,"rb");if(!f)return false;
    char data[64]{};
    const auto n=std::fread(data,1,sizeof data,f);
    const bool ok=n==len&&!std::memcmp(data,marker,len)&&!std::ferror(f);
    std::fclose(f);return ok;
}
static bool initially_empty_cache() {
    constexpr char marker[]="JET2_TITLE_FULL_PRELOAD_FIXTURE_V1\n";
    if(!read_marker("game:/fixture/synthetic_title_full_preload.id",marker,sizeof marker-1))
        return false;
    for(auto path:cached) {
        FILE* f=std::fopen(path,"rb");
        if(f){std::fclose(f);return false;}
    }
    return true;
}
static bool cache_matches() {
    for(unsigned n=0;n<2;++n){
        FILE* a=std::fopen(press[n],"rb");FILE* b=std::fopen(cached[n],"rb");
        bool valid=a&&b;
        unsigned char aa[4096],bb[4096];
        if(valid){
            for(unsigned i=0;i<0x100000/sizeof aa;++i)
                if(std::fread(aa,1,sizeof aa,a)!=sizeof aa||
                   std::fread(bb,1,sizeof bb,b)!=sizeof bb||
                   std::memcmp(aa,bb,sizeof aa)){valid=false;break;}
            if(valid&&(std::fgetc(a)!=EOF||std::fgetc(b)!=EOF||std::ferror(a)||std::ferror(b)))
                valid=false;
        }
        if(a)std::fclose(a);
        if(b)std::fclose(b);
        if(!valid)return false;
    }
    return true;
}
static DWORD key(eFILETYPE type,UINT id,UINT y,UINT z) {
    return static_cast<DWORD>(reinterpret_cast<uintptr_t>(FileGet(type,id,y,z)));
}
static bool texture(DWORD key,UINT width=4,UINT height=4){
    int slot=g_textureSlots.getTexIndex(key);
    if(slot<0||slot>=g_textureCount||!g_textures||!g_textures[slot])return false;
    D3DSURFACE_DESC d{};D3DTexture_GetLevelDesc(g_textures[slot],0,&d);
    return d.Width==width&&d.Height==height;
}
static bool model(const CModel* m){
    return m&&m->matrixCount==1&&m->meshes&&m->meshes[0].entry&&m->entryList;
}
static bool motion(const Motion* m){
    return m&&m->frames==2&&m->bones==1;
}
static bool bank(CTrtSoundXbox* sound,UINT id,UINT count) {
    if(!sound||!sound->managers[id])return false;
    int index=sound->FindWavInfo(id);
    if(index<0||!sound->wavInfoArrs[index])return false;
    const auto* w=sound->wavInfoArrs[index];
    if(w->id!=id||w->count!=count||!w->dataSizes||!w->formats)return false;
    for(unsigned i=0;i<count;++i)if(w->dataSizes[i]!=300)return false;
    return true;
}
static bool all_resources() {
    for(auto r:resources)if(!FileCheck(r.type,r.id))return false;
    return true;
}
static bool check_loaded_index(unsigned i) {
    if(i>=count||!FileCheck(resources[i].type,resources[i].id))return false;
    switch(i){
    case 0:return FileGet(eFILETYPE_TITLE,0,0,0)&&FileGet(eFILETYPE_TITLE,0,1,0);
    case 1:{
        auto* bin=static_cast<MissionBin*>(FileGet(eFILETYPE_MISSIONBIN,0x5A,0,0));
        return bin&&bin->stageId==0x10000&&bin->totalTags==1;
    }
    case 2:{
        auto* head=static_cast<MissionDatRecordHead*>(FileGet(eFILETYPE_MISSIONDAT,0x5A,0,0));
        auto* draw=static_cast<BatchDrawRecord*>(FileGet(eFILETYPE_MISSIONDAT,0x5A,1,0));
        return head&&head->index==0&&draw&&draw->primCount==1;
    }
    case 3:{
        const auto k=key(eFILETYPE_MISC,0,0,2);
        return k==0xD1000016&&texture(k);
    }
    case 4:{
        const auto k=key(eFILETYPE_STAGEOBJ,1,0,0);
        auto* m=static_cast<CModel*>(FileGet(eFILETYPE_STAGEOBJ,1,2,0x400));
        auto* mo=static_cast<Motion*>(FileGet(eFILETYPE_STAGEOBJ,1,3,0x400));
        return k==0xD1000017&&texture(k)&&model(m)&&motion(mo)&&m->partTextures&&
            m->partTextures[0]==1&&m->partTextures[1]==k;
    }
    case 5:{
        // L'id6 comune e l'id1 specifico appartengono entrambi al vero loader.
        auto* a=static_cast<ParticleParams*>(FileGet(eFILETYPE_EFFECT,6,0,0));
        auto* b=static_cast<ParticleParams*>(FileGet(eFILETYPE_EFFECT,1,0,0));
        if(!FileCheck(eFILETYPE_EFFECT,6)||!a||!b||a->life!=30||b->life!=30||
           a->textureKey!=0xD100001B||b->textureKey!=0xD1000041||
           a->mesh||b->mesh||a->next||b->next)return false;
        return texture(a->textureKey)&&texture(b->textureKey)&&
            key(eFILETYPE_EFFECT,1,1,0)==0xD1000019&&key(eFILETYPE_EFFECT,1,1,1)==0xD100001A&&
            texture(0xD1000019)&&texture(0xD100001A);
    }
    case 6:{
        auto* p=static_cast<PeopleFile*>(FileGet(eFILETYPE_PEOPLE,0,0,0));
        return p&&p->present&&p->modelCount==1&&p->models&&model(p->models[0])&&
            p->partTexturesCount==1&&p->partTextures&&p->partTextures[0]&&
            p->models[0]->partTextures==p->partTextures[0]&&
            p->variantAnimationCount==1&&p->variantAnimations&&motion(p->variantAnimations[0])&&
            p->sharedAnimationCount==1&&p->sharedAnimations&&motion(p->sharedAnimations[0])&&
            p->textureCount==1&&p->textureKeys&&p->textureKeys[0]==0xD1000051&&texture(p->textureKeys[0]);
    }
    case 7:{
        auto* track=static_cast<const UINT*>(FileGet(eFILETYPE_CAROBJ,1,0,0x400));
        auto* a=static_cast<CModel*>(FileGet(eFILETYPE_CAROBJ,1,2,0x400));
        auto* b=static_cast<CModel*>(FileGet(eFILETYPE_CAROBJ,1,3,0x400));
        return track&&track[0]==2&&track[1]==10&&model(a)&&model(b)&&a->partTextures&&b->partTextures&&
            a->partTextures[0]==1&&b->partTextures[0]==1&&
            a->partTextures[1]==0xD1000052&&b->partTextures[1]==0xD1000053&&
            key(eFILETYPE_CAROBJ,1,1,0x400)==0xD1000052&&texture(0xD1000052)&&texture(0xD1000053);
    }
    case 8:case 9:{
        auto* s=static_cast<StageBin*>(FileGet(eFILETYPE_STAGE1,0x10000,0,0));
#ifdef JET2_SYNTHETIC_TITLE_LIVE_SORTED
        // La fixture ordinata estende i due set, senza cambiare la proprietà
        // delle risorse: al primo caricamento il gruppo 1 è ancora assente.
        if(!s||s->modelCnt!=4||!s->models||!s->modelSets||!s->fileBuf||
           s->fileBuf->modelSetStarts[0]!=0||s->fileBuf->modelSetStarts[1]!=1||
           s->fileBuf->modelSetStarts[2]!=2)return false;
        int slots[4]{};
        for(unsigned group=0;group<2;++group){
            const auto& set=s->modelSets[group];
            const bool loaded=group==0||i==9;
            if(bool(s->IsGroupLoaded(group))!=loaded)return false;
            if(!loaded){
                if(set.list||set.handle)return false;
                for(unsigned id=group;id<4;id+=2){
                    // Il costruttore inizializza model e refs, non partTextures.
                    if(s->models[id].model||s->models[id].refs!=0||
                       g_textureSlots.getTexIndex(0xD2000001+id)>=0)return false;
                }
                continue;
            }
            if(!set.list||!set.handle||set.list->count!=2||
               set.list->models[0]!=group||set.list->models[1]!=group+2)return false;
            for(unsigned id=group;id<4;id+=2){
                const auto& m=s->models[id];const DWORD k=0xD2000001+id;
                if(m.refs!=1||m.kind!=1||m.lighting||!model(m.model)||
                   !m.partTextures||m.partTextures[0]!=1||m.partTextures[1]!=k||
                   m.model->partTextures!=m.partTextures||!texture(k))return false;
                slots[id]=g_textureSlots.getTexIndex(k);
                if(m.model->GetPartTexture(0)!=slots[id])return false;
            }
            if(slots[group]==slots[group+2]||
               s->models[group].model==s->models[group+2].model)return false;
        }
        if(i==9)for(unsigned a=0;a<4;++a)for(unsigned b=a+1;b<4;++b)
            if(slots[a]==slots[b]||s->models[a].model==s->models[b].model)return false;
        return true;
#else
        if(!s||s->modelCnt!=2||!s->models||!s->modelSets||!s->fileBuf||
           s->fileBuf->modelSetStarts[1]!=1||s->fileBuf->modelSetStarts[2]!=2||
           !s->IsGroupLoaded(0)||!model(s->models[0].model))return false;
        if(!s->modelSets[0].list||!s->modelSets[0].handle||
           s->modelSets[0].list->count!=1||s->modelSets[0].list->models[0]!=0||
           s->models[0].refs<=0)return false;
        if(i==8)return !s->IsGroupLoaded(1)&&!s->modelSets[1].list;
        return s->IsGroupLoaded(1)&&s->modelSets[1].list&&s->modelSets[1].handle&&
            s->modelSets[1].list->count==1&&s->modelSets[1].list->models[0]==1&&
            s->models[1].refs>0&&model(s->models[1].model);
#endif
    }
    case 10:{
        auto* tag=static_cast<TagImageFile*>(FileGet(eFILETYPE_MARKPRESSORTEX,0,0,0));
        auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
        return tag&&tag->done&&!tag->file&&!tag->multiplayer&&fm&&
            fm->returnChapterNo==0&&!fm->tagFallbackUsed&&cache_matches();
    }
    case 11:return FileGet(eFILETYPE_MARKDEFAULT,0,0,0)&&
        g_lpActMan->GetGlobal(eGLOBAL_MARKDEFAULTLOADED)!=0&&
        g_textureSlots.getTexIndex(0x102)!=g_textureSlots.getTexIndex(0x103)&&
        texture(0x102,1024,1024)&&texture(0x103,1024,1024);
    default:return false;
    }
}
// Rilasciare soltanto record già pubblicati; pending ownership rimane al
// FileManager/loader destructor. MARKPRESSORTEX ha Nop1Arg come freer.
static bool release_loaded() {
    auto* fm=static_cast<FileManager*>(g_lpActMan->GetAction(eACTID_FILEMANAGER));
    if(!fm)return false;
    bool ok=true;
    for(unsigned n=count;n>0;--n){
        const auto r=resources[n-1];
        if(r.type==eFILETYPE_MARKPRESSORTEX)continue;
        if(fm->readPending&&fm->currentFileType==r.type&&fm->currentFileId==r.id)continue;
        if(!FileCheck(r.type,r.id))continue;
        FileFree(r.type,r.id);
        if(FileCheck(r.type,r.id))ok=false;
    }
    return ok;
}
} // namespace title_preload
