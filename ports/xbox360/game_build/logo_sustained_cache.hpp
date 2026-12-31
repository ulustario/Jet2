// Osservatore del vero preload e costruttore cache, senza scritture negli stati.
#pragma once
#include "JSRF/Files/LoadedFiles.hpp"
#include "JSRF/Files/MotionFile.hpp"
#include "JSRF/Mission/CModel.hpp"
#include "JSRF/Sound/CTrtSoundXbox.hpp"
#include "JSRF/Files/CCacheBuilder.hpp"
#include "title_preload_oracle.hpp"

extern "C" void jet2_core_log(const char*);

namespace title_logo_cache {
static bool absent(const char* path) {
    FILE* f=std::fopen(path,"rb");if(!f)return true;
    std::fclose(f);return false;
}
static constexpr const char* cacheRoot="game:/fixture/save/cache/Media/Cache";
static constexpr const char* sourceRoot="game:/fixture/Media/Cache";
static void filename(char* name,size_t n,unsigned i,bool table) {
    std::snprintf(name,n,table?"Cache%02u.tbl":"Payload%02u.bin",i);
}
static bool initially_empty() {
    constexpr char marker[]="JET2_TITLE_CACHE_FIXTURE_V1\n";
    if(!title_preload::read_marker("game:/fixture/synthetic_title_cache.id",marker,sizeof marker-1)||
       !title_preload::initially_empty_cache())return false;
    char p[160],name[40];
    for(unsigned i=0;i<9;++i){
        for(unsigned t=0;t<2;++t){
            filename(name,sizeof name,i,t==0);
            std::snprintf(p,sizeof p,"%s/%s",cacheRoot,name);
            if(!absent(p))return false;
            std::snprintf(p,sizeof p,"%s/%s~",cacheRoot,name);
            if(!absent(p))return false;
        }
        std::snprintf(p,sizeof p,"%s/JSRF_CACHE_COMPLETE%02u.CMP",cacheRoot,i);
        if(!absent(p))return false;
    }
    std::snprintf(p,sizeof p,"%s/JSRF_CACHE_COMPLETE.CMP",cacheRoot);
    return absent(p);
}
static bool empty_file(const char* path) {
    FILE* f=std::fopen(path,"rb");if(!f)return false;
    const bool ok=std::fgetc(f)==EOF&&!std::ferror(f);
    std::fclose(f);return ok;
}
static bool copies_equal(const char* a,const char* b) {
    FILE* fa=std::fopen(a,"rb");FILE* fb=std::fopen(b,"rb");
    bool ok=fa&&fb;
    unsigned char src[512],dst[512];
    for(unsigned j=0;ok&&j<8;++j)
        ok=std::fread(src,1,sizeof src,fa)==sizeof src&&
           std::fread(dst,1,sizeof dst,fb)==sizeof dst&&!std::memcmp(src,dst,sizeof src);
    if(ok)ok=std::fgetc(fa)==EOF&&std::fgetc(fb)==EOF&&!std::ferror(fa)&&!std::ferror(fb);
    if(fa)std::fclose(fa);
    if(fb)std::fclose(fb);
    return ok;
}
static bool outputs() {
    char p[160],q[160],name[40];
    for(unsigned i=0;i<9;++i){
        for(unsigned t=0;t<2;++t){
            filename(name,sizeof name,i,t==0);
            std::snprintf(p,sizeof p,"%s/%s",sourceRoot,name);
            std::snprintf(q,sizeof q,"%s/%s",cacheRoot,name);
            if(!copies_equal(p,q))return false;
            std::snprintf(q,sizeof q,"%s/%s~",cacheRoot,name);
            if(!absent(q))return false;
        }
        std::snprintf(p,sizeof p,"%s/JSRF_CACHE_COMPLETE%02u.CMP",cacheRoot,i);
        if(!empty_file(p))return false;
    }
    std::snprintf(p,sizeof p,"%s/JSRF_CACHE_COMPLETE.CMP",cacheRoot);
    return empty_file(p);
}
struct Observer {
    CFileLoader* loader=nullptr;
    CCacheBuilder* builder=nullptr;
    unsigned previous=0;
    bool retired=false,active=false,complete=false;
    const char* observe(CActSequence* seq,CLogoScreen* logo) {
        auto* nowBuilder=static_cast<CCacheBuilder*>(g_lpActMan->GetAction(eACTID_CACHEBUILDER));
        if(!builder&&nowBuilder){
            if(nowBuilder->m_lpParent!=seq||nowBuilder->active||nowBuilder->currentTable!=-1||
               nowBuilder->state!=eCACHESTATE_PICKTABLE)return "JET2_LOGO_COLD_CACHE FAIL: initial builder";
            builder=nowBuilder;
            jet2_core_log("JET2_LOGO_COLD_CACHE REGISTERED: inactive original builder");
        }
        if(!logo)return nullptr;
        auto* current=static_cast<CFileLoader*>(g_lpActMan->GetAction(eACTID_FILELOADER));
        if(!retired){
            if(!loader){if(!current)return "JET2_LOGO_COLD_CACHE FAIL: missing initial loader";loader=current;}
            if(current&&(current!=loader||current->cancelRequested))return "JET2_LOGO_COLD_CACHE FAIL: replaced/canceled loader";
            const unsigned index=current?current->fileIndex:title_preload::count;
            if(index<previous||index>title_preload::count||index>previous+1)
                return "JET2_LOGO_COLD_CACHE FAIL: loader index chronology";
            if(index>previous){
                if(!title_preload::check_loaded_index(previous)){
                    char line[128];std::snprintf(line,sizeof line,"JET2_LOGO_COLD_CACHE FILE FAIL: index=%u",previous);
                    jet2_core_log(line);return "JET2_LOGO_COLD_CACHE FAIL: actual resource oracle";
                }
                char line[124];std::snprintf(line,sizeof line,"JET2_LOGO_COLD_CACHE FILE: index=%u",previous);
                jet2_core_log(line);previous=index;
            }
            if(!current){
                if(previous!=title_preload::count||!title_preload::all_resources())
                    return "JET2_LOGO_COLD_CACHE FAIL: early retirement";
                auto* sound=static_cast<CTrtSoundXbox*>(g_lpActMan->GetAction(eACTID_SOUNDMANAGER));
                if(!title_preload::bank(sound,52,41)||!title_preload::bank(sound,50,31))
                    return "JET2_LOGO_COLD_CACHE FAIL: actual banks";
                retired=true;jet2_core_log("JET2_LOGO_COLD_CACHE PRELOAD: all twelve original groups retired");
            }
        } else if(current)return "JET2_LOGO_COLD_CACHE FAIL: loader rereregistered";
        if(nowBuilder){
            if(nowBuilder!=builder||complete)return "JET2_LOGO_COLD_CACHE FAIL: replaced builder";
            if(nowBuilder->active){
                if(!retired||!logo->cacheBuilderStarted)return "JET2_LOGO_COLD_CACHE FAIL: premature activation";
                if(!active){active=true;jet2_core_log("JET2_LOGO_COLD_CACHE ACTIVE: original cache activation");}
            } else if(active)return "JET2_LOGO_COLD_CACHE FAIL: premature deactivation";
        } else if(builder&&!complete){
            if(!retired||!active||!logo->cacheBuilderStarted||!outputs())
                return "JET2_LOGO_COLD_CACHE FAIL: incomplete cache or originals differ";
            complete=true;
            jet2_core_log("JET2_LOGO_COLD_CACHE COMPLETE: eighteen exact copies ten native CMP no temporary files");
        }
        return nullptr;
    }
};
}
