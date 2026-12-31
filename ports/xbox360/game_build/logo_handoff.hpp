// Osservazione dei cinque quad originali durante i quindici stati di fade.
#pragma once
namespace logo_handoff {
struct Rect {int x0,y0,x1,y1;};
struct Rgb {int r,g,b;};
static bool visual(unsigned state,unsigned language,unsigned adx,std::uint64_t serial) {
    // Rettangoli del codice originale CLogoScreen.cpp, non texture commerciali.
    Rect rect{};
    Rgb fg{255,0,0},bg{0,0,0};
    switch(state) {
    case 4:rect={211,187,434,290};bg={255,255,255};break;
    case 7:
        switch(adx){
        case 0:rect={232,141,408,337};break;
        case 1:rect={239,141,401,336};break;
        case 2:rect={239,133,401,344};break;
        default:return false;
        }
        break;
    case 10:rect={213,201,425,277};bg={35,31,32};break;
    case 15:break; // terminale coperto dal vero fade nero opaco
    case 13:
        if(language>5)return false;
        rect=language==0?Rect{113,74,545,404}:Rect{94,52,537,411};
        fg={0,0,255};break;
    default:return false;
    }
    constexpr unsigned width=640,height=480,bytes=width*height*4;
    auto* raw=static_cast<unsigned char*>(std::malloc(bytes));
    if(!raw)return false;
    bool ok=Jet2ReadStageCapture(serial,raw,bytes);
    unsigned checked=0,errors=0;
    if(ok){
        for(int y=0;y<int(height);++y)for(int x=0;x<int(width);++x){
            const bool inner=state!=15&&x>=rect.x0+4&&x<rect.x1-4&&y>=rect.y0+4&&y<rect.y1-4;
            const bool edge=state!=15&&x>=rect.x0-4&&x<rect.x1+4&&y>=rect.y0-4&&y<rect.y1+4&&!inner;
            if(edge)continue;
            const auto v=raw+(y*width+x)*4;
            const auto c=inner?fg:bg;
            ++checked;
            if(std::abs(int(v[2])-c.r)>8||std::abs(int(v[1])-c.g)>8||std::abs(int(v[0])-c.b)>8)++errors;
        }
        char path[80];std::snprintf(path,sizeof path,"game:/jet2_logo_state%02u.ppm",state);
        FILE* f=std::fopen(path,"wb");
        if(!f)ok=false;
        else{
            ok=std::fprintf(f,"P6\n640 480\n255\n")>0;
            for(unsigned y=0;y<height&&ok;++y){
                unsigned char row[width*3];
                for(unsigned x=0;x<width;++x){
                    auto v=raw+(y*width+x)*4;
                    row[x*3]=v[2];row[x*3+1]=v[1];row[x*3+2]=v[0];
                }
                ok=std::fwrite(row,1,sizeof row,f)==sizeof row;
            }
            ok=std::fclose(f)==0&&ok;
        }
    }
    std::free(raw);
    char line[180];
    std::snprintf(line,sizeof line,
        "JET2_LOGO_HANDOFF PIXELS state=%u language=%u adx=%u serial=%llu checked=%u errors=%u",
        state,language,adx,static_cast<unsigned long long>(serial),checked,errors);
    jet2_core_log(line);
    return ok&&checked>290000&&!errors;
}
struct Observer {
    unsigned state=~0u,visualMask=0,entered=0,lastSequence=~0u;
    std::uint64_t lastSerial=0;
    bool terminalWarning=false,retired=false;
    static constexpr unsigned expectedMask=(1<<4)|(1<<7)|(1<<10)|(1<<13)|(1<<15);
    const char* observe(CLogoScreen* logo,unsigned tick) {
        const unsigned now=logo->logoDisplayState;
        if(now==state)return nullptr;
        if((state==~0u&&now!=0)||(state!=~0u&&now!=state+1)||now>15)
            return "JET2_LOGO_HANDOFF FAIL: skipped original state";
        if(state==1||state==4||state==7||state==10){
            if(tick-entered!=121)return "JET2_LOGO_HANDOFF FAIL: original sustained tick duration";
        } else if(state==13&&tick-entered!=721)
            return "JET2_LOGO_HANDOFF FAIL: original legal tick duration";
        if(state==4||state==7||state==10||state==13){
            if(!(visualMask&(1<<state)))return "JET2_LOGO_HANDOFF FAIL: missed sustained frame";
        }
        state=now;entered=tick;
        char line[112];std::snprintf(line,sizeof line,"JET2_LOGO_HANDOFF STATE %u tick=%u",state,tick);
        jet2_core_log(line);
        return nullptr;
    }
    bool frame(CLogoScreen* logo,const CFadeManager* fade,std::uint64_t serial) {
        const auto now=logo->logoDisplayState;
        if(now!=4&&now!=7&&now!=10&&now!=13&&now!=15)return true;
        if((visualMask&(1<<now))||(now!=15&&logo->logoSustainedFramecount<8))return true;
        const DWORD colour=now==15?0xFF000000u:0;
        if(!fade->m_bFadeOver||fade->m_dwCurrentColour!=colour||serial<=lastSerial||
           !visual(now,static_cast<unsigned>(logo->language),logo->adxLogoBufIndex,serial))
            return false;
        visualMask|=1<<now;lastSerial=serial;return true;
    }
    const char* after_logo(CActSequence* seq,bool stable,bool cacheReady) {
        if(!retired){
            if(state!=15||visualMask!=expectedMask||!stable||!cacheReady)
                return "JET2_LOGO_HANDOFF FAIL: incomplete natural logo/cache";
            retired=true;jet2_core_log("JET2_LOGO_HANDOFF RETIRED: original CLogoScreen destroyed");
        }
        const unsigned now=seq->m_NextMethod;
        if(now!=lastSequence){
            const bool ok=lastSequence==~0u
                ? (now==eSEQUENCE_WaitDestructLogos||now==eSEQUENCE_FreeLogos)
                : (now==lastSequence+1);
            if(!ok||now>eSEQUENCE_SetMethodAfterTitle)
                return "JET2_LOGO_HANDOFF FAIL: sequence transition";
            lastSequence=now;
            char line[100];std::snprintf(line,sizeof line,"JET2_LOGO_HANDOFF SEQUENCE %u",now);
            jet2_core_log(line);
        }
        return nullptr;
    }
};
}
