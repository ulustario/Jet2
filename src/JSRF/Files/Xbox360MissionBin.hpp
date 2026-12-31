#pragma once
#include "Xbox360Disc.hpp"
#include "Xbox360MissionResource.hpp"
#include <map>
#include <vector>
#include <utility>
#include <set>
#include <algorithm>
namespace jet2::xbox360::disc {
// Mssn header PPC32 0x220: padding 0x24..0x33, 0x124..0x173,
// playerItemWeights 0x19C..0x21B sono BYTE e non vanno scambiati.
struct MissionBinPlan {
    struct Range {std::size_t end;unsigned schema;};
    std::map<std::size_t,Range> ranges;
    std::vector<std::pair<std::size_t,std::size_t>> words,halves;
    std::map<std::size_t,std::uint32_t> pointers;
};
class MissionBinPlanner {
    const std::uint8_t* bytes;
    std::size_t size;
    View v;
    MissionBinPlan p;
    bool claim(std::size_t at,std::size_t len,unsigned schema){
        if(!len||!v.fits(at,len)||(schema!=0&&at%4))return false;
        auto found=p.ranges.lower_bound(at);
        if(found!=p.ranges.end()&&found->first==at)return found->second.end==at+len&&found->second.schema==schema;
        if(found!=p.ranges.end()&&at+len>found->first)return false;
        if(found!=p.ranges.begin()&&std::prev(found)->second.end>at)return false;
        p.ranges.emplace(at,MissionBinPlan::Range{at+len,schema});return true;
    }
    void words(std::size_t at,std::size_t len){
        if(len)p.words.push_back({at,at+len});
    }
    bool ptr(std::size_t field,std::uint32_t off){
        if(off&&!v.fits(off,1))return false;
        auto [it,ok]=p.pointers.emplace(field,off);
        return ok||it->second==off;
    }
    bool array(std::size_t at,std::uint32_t count,std::size_t stride,unsigned schema){
        return !count|| (count<=65536&&at>=0x220&&v.array(at,count,stride)&&claim(at,count*stride,schema));
    }
    bool list(std::size_t header,std::size_t stride,unsigned schema,std::uint32_t& at,std::uint32_t& count){
        if(!v.le32(header,at)||!v.le32(header+4,count))return false;
        if(!count){at=0;return ptr(header,0);}
        return at&&array(at,count,stride,schema)&&ptr(header,at);
    }
    bool flat(std::size_t header,std::size_t stride,unsigned schema,std::size_t prefix=0,std::size_t tailAt=0){
        std::uint32_t at=0,n=0;
        if(!list(header,stride,schema,at,n))return false;
        for(std::size_t i=0;i<n;++i){
            auto r=at+i*stride;words(r,prefix?prefix:stride);
            if(tailAt)words(r+tailAt,stride-tailAt);
        }
        return true;
    }
    bool lists(std::size_t header,std::size_t stride,unsigned schema){
        std::uint32_t at=0,n=0;
        if(!list(header,8,2,at,n))return false;
        words(at,n*8u);
        for(std::size_t i=0;i<n;++i)if(!flat(at+i*8,stride,schema))return false;
        return true;
    }
    bool string(std::uint32_t off){
        if(!off)return true;
        if(off<0x220||!v.fits(off,1))return false;
        std::size_t end=off;while(end<size&&end-off<65536&&bytes[end])++end;
        if(end==size||end-off>=65536)return false;
        // I puntatori possono condividere il medesimo suffisso; registra byte raw,
        // impedendo che una futura interpretazione numerica li sovrascriva.
        for(std::size_t i=off;i<=end;++i)if(!claim(i,1,0))return false;
        return true;
    }
    bool cmdArgs(std::size_t op,std::size_t args){
        std::uint32_t opcode=0;if(!v.le32(op,opcode)||opcode>247)return false;
        if(opcode==0xBE||opcode==0xBF||opcode==0xC0||opcode==0xE8||opcode==0xE9||opcode==0xEA||opcode==0xEF){
            for(unsigned i=0;i<7;++i){
                std::uint32_t s=0;auto field=args+i*4;
                if(!v.le32(field,s)||!string(s)||!ptr(field,s))return false;
            }
        }
        return true;
    }
    bool exitArgs(std::size_t op,std::size_t args){
        std::uint32_t opcode=0;
        if(!v.le32(op,opcode)||!v.fits(args,16*4))return false;
        // CMission::handleMssnExit usa un dominio distinto dai Cmd normali.
        // 251/252/253 leggono due interi (missione successiva e spawn);
        // 254/255/257 non leggono argomenti. Nessuno contiene puntatori.
        // I 16 argomenti rimangono parole numeriche nella normalizzazione.
        switch(opcode){
            case 251:case 252:case 253:case 254:case 255:case 257:return true;
            default:return false;
        }
    }
    bool commands(std::size_t header,bool exits){
        std::uint32_t at=0,n=0;auto stride=exits?0x44u:0x54u;
        if(!list(header,stride,exits?4:3,at,n))return false;
        words(at,n*stride);
        for(std::size_t i=0;i<n;++i){
            auto r=at+i*stride;
            if(exits){if(!exitArgs(r,r+4))return false;}
            else if(!flat(r,4,5)||!flat(r+8,4,5)||!cmdArgs(r+16,r+20))return false;
        }
        return true;
    }
    bool resources(){
        std::uint32_t at=0,n=0;
        if(!list(0x34,0x20,6,at,n)||n>mission_resource_limit)return false;
        words(at,n*0x20u);
        for(std::size_t i=0;i<n;++i){
            auto r=at+i*0x20;std::uint32_t type=0;
            if(!v.le32(r,type)||type>=33||!flat(r+8,4,5)||!flat(r+16,4,5))return false;
        }
        return true;
    }
    bool talk(){
        std::uint32_t at=0,n=0;if(!list(0xA4,0x170,7,at,n))return false;
        words(at,n*0x170u); // matrix dichiarata BYTE ma letta come float[16] da LoadMatrix.
        for(std::size_t i=0;i<n;++i)if(!flat(at+i*0x170+0x168,0x48,8))return false;
        return true;
    }
    bool challenges(){
        std::uint32_t at=0,n=0;if(!list(0xB4,8,2,at,n))return false;
        words(at,n*8u);
        for(std::size_t i=0;i<n;++i){
            std::uint32_t data=0,count=0;
            if(!list(at+i*8,0x20,9,data,count))return false;
            words(data,count*0x20u);
            for(std::size_t j=0;j<count;++j){
                auto r=data+j*0x20;
                if(!flat(r+0x10,0x90,10)||!flat(r+0x18,0x90,10))return false;
            }
        }
        return true;
    }
    bool graph(){
        std::uint32_t at=0,n=0;if(!list(0x54,12,11,at,n))return false;
        words(at,n*12u);
        for(std::size_t i=0;i<n;++i){
            auto r=at+i*12;std::uint32_t cnt=0,points=0,matrix=0;
            if(!v.le32(r,cnt)||!v.le32(r+4,points)||!v.le32(r+8,matrix)||(!cnt!=!points)||
                !array(points,cnt,0x2C,12)||!ptr(r+4,points))return false;
            words(points,cnt*0x2Cu);
            for(std::size_t j=0;j<cnt;++j){
                auto x=points+j*0x2C;std::uint32_t lc=0,links=0;
                if(!v.le32(x+0x24,lc)||!v.le32(x+0x28,links)||(!lc!=!links)||
                    !array(links,lc,16,13)||!ptr(x+0x28,links))return false;
                words(links,lc*16u);
                for(std::size_t k=0;k<lc;++k){std::uint32_t target=0;if(!v.le32(links+k*16,target)||target>=cnt)return false;}
            }
            if(matrix){if(!array(matrix,1,0x40,14))return false;words(matrix,0x40);}
            if(!ptr(r+8,matrix))return false;
        }
        return true;
    }
    bool deathWarps(){
        std::uint32_t at=0,n=0;if(!list(0xF4,0x30,15,at,n))return false;
        words(at,n*0x30u);
        for(std::size_t i=0;i<n;++i)if(!flat(at+i*0x30+4,0x30,16))return false;
        return true;
    }
    bool tag(){
        std::uint32_t at=0,n=0;if(!list(0x44,8,2,at,n))return false;
        words(at,n*8u);
        for(std::size_t i=0;i<n;++i){
            std::uint32_t entries=0,count=0;
            if(!list(at+i*8,12,17,entries,count))return false;
            words(entries,count*12u);
            for(std::size_t j=0;j<count;++j){
                auto r=entries+j*12;std::uint32_t kind=0,data=0;
                if(!v.le32(r,kind)||!v.le32(r+8,data)||kind>2)return false;
                if(!data){if(kind==0)return false;continue;}
                if(kind!=0){if(!array(data,1,0x30,26)||!ptr(r+8,data))return false;words(data,0x30);continue;}
                if(!array(data,1,0xB8,18)||!ptr(r+8,data))return false;
                words(data,0xB8);
                if(!flat(data+0x9C,0xA8,19))return false;
                for(auto field:{0xACu,0xB0u,0xB4u}){
                    std::uint32_t off=0;if(!v.le32(data+field,off)||!ptr(data+field,off))return false;
                    if(off){
                        auto stride=field==0xAC?0x50u:(field==0xB0?0x90u:0x40u);
                        if(!array(off,1,stride,20+field))return false;
                        words(off,field==0xAC?0x48u:stride);
                    }
                }
            }
        }
        return true;
    }
    bool pedestrians(){
        std::uint32_t at=0,n=0;if(!list(0x9C,8,2,at,n))return false;
        words(at,n*8u);
        for(std::size_t i=0;i<n;++i){
            std::uint32_t records=0,count=0;
            if(!list(at+i*8,0x14,36,records,count))return false;
            if(!count)continue;
            bool terminated=false;
            for(std::size_t j=0;j<count;++j){
                auto r=records+j*0x14;std::uint8_t kind=0,points=0,variant=0;
                if(!v.u8(r,kind)||!v.u8(r+1,variant)||!v.u8(r+3,points))return false;
                if(kind==0xFF){terminated=true;break;}
                if(kind>=0x31)return false;
                words(r+4,0x10);std::uint32_t path=0;
                if(!v.le32(r+4,path)||(!points!=!path)||!array(path,points,12,37)||!ptr(r+4,path))return false;
                words(path,points*12u);
            }
            if(!terminated){std::uint8_t end=0;auto off=records+count*0x14u;
                if(!v.u8(off,end)||end!=0xFF||!claim(off,1,0))return false;}
        }
        return true;
    }
    bool pathSegment(std::uint32_t at){
        std::uint32_t points=0,n=0;
        if(!list(at+0x10,0xD0,38,points,n)||!flat(at+0x18,4,39))return false;
        words(at,8);words(at+0x10,0x10);
        for(std::size_t i=0;i<n;++i){
            auto r=points+i*0xD0;
            words(r,0xA0);words(r+0xAC,0x18);
            if(!flat(r+0xB4,4,39))return false;
            std::uint32_t off=0,count=0;
            if(!list(r+0xBC,4,40,off,count))return false;
            words(off,count*4u);
            for(std::size_t j=0;j<count;++j){std::uint32_t k=0;v.le32(off+j*4,k);if(k>=n)return false;}
        }
        return true;
    }
    bool playerPaths(){
        std::uint32_t at=0,n=0;if(!list(0xDC,16,41,at,n))return false;
        words(at,n*16u);
        for(std::size_t i=0;i<n;++i){
            auto r=at+i*16;std::uint32_t parts=0,count=0,sections=0,sc=0;
            if(!list(r,8,42,parts,count)||!list(r+8,8,43,sections,sc))return false;
            words(parts,count*8u);words(sections,sc*8u);
            for(std::size_t j=0;j<count;++j){
                auto x=parts+j*8;std::uint32_t kind=0,off=0;
                if(!v.le32(x,kind)||!v.le32(x+4,off)||kind>1||!off||!ptr(x+4,off))return false;
                if(kind==0){if(!array(off,1,0x20,44)||!pathSegment(off))return false;}
                else{
                    if(!array(off,1,12,45))return false;
                    words(off,12);
                    std::uint32_t segs=0,nseg=0;
                    if(!list(off+4,0x20,44,segs,nseg))return false;
                    for(std::size_t k=0;k<nseg;++k)if(!pathSegment(segs+k*0x20))return false;
                }
            }
            for(std::size_t j=0;j<sc;++j){
                auto x=sections+j*8;std::uint32_t kind=0,off=0;
                if(!v.le32(x,kind)||!v.le32(x+4,off)||(kind&0xFFFF)>2||!off||!ptr(x+4,off))return false;
                auto sectionKind=kind&0xFFFF;
                auto bytes=sectionKind==0?0x60u:0x90u;
                if(!array(off,1,bytes,46+sectionKind))return false;
                words(off,bytes);
            }
        }
        return true;
    }
    bool recordings(){
        std::uint32_t at=0,n=0;if(!list(0xE4,4,49,at,n))return false;
        words(at,n*4u);
        for(std::size_t i=0;i<n;++i){
            std::uint32_t off=0;if(!v.le32(at+i*4,off)||!off||!ptr(at+i*4,off)||!array(off,1,0x34,50))return false;
            words(off,0x34);if(!ptr(off+0x2C,off+0x34))return false;
            // path originale non viene relocato dal reader; per replay non è usato.
            if(!ptr(off+0x30,0))return false;
            auto begin=std::size_t(off)+0x34,end=begin;
            for(;;){
                std::uint16_t frames=0;if(!v.fits(end,8)||!v.le16(end,frames)||!(frames&0x7FFF))return false;
                end+=8;if(frames&0x8000)break;
            }
            if(!claim(begin,end-begin,51))return false;
            p.halves.push_back({begin,end});
        }
        return true;
    }
    bool enemies(){
        std::uint32_t at=0,n=0;if(!list(0x4C,0x14,52,at,n))return false;
        words(at,n*0x14u);
        for(std::size_t i=0;i<n;++i){
            auto r=at+i*0x14;std::uint32_t kind=0,region=0,regionKind=0,count=0,data=0;
            if(!v.le32(r,kind)||!v.le32(r+4,regionKind)||!v.le32(r+8,region)||
               !v.le32(r+12,count)||!v.le32(r+16,data)||kind>=29||(region&&regionKind>4)||!ptr(r+8,region)||!ptr(r+16,data))return false;
            if(region){constexpr unsigned stride[]={0x30,8,24,24,4};
                if(!array(region,1,stride[regionKind],53+regionKind))return false;
                words(region,stride[regionKind]);}
            if(!data){if(count)return false;continue;}
            unsigned stride=0, schema=0, items=count;
            switch(kind){
            case 0:case 3:case 4:case 5:case 28:stride=0x1C;schema=58;items=1;break;
            case 1:stride=0x10;schema=59;break;
            case 2:case 6:case 7:case 8:case 9:case 11:stride=0x18;schema=60;break;
            case 10:stride=0x18;schema=61;break;
            case 12:case 18:stride=12;schema=62;break;
            case 15:case 17:case 21:case 22:case 24:case 25:case 26:stride=0x1C;schema=63;break;
            case 16:stride=0x20;schema=64;break;
            case 19:case 23:stride=0x18;schema=65;items=1;break;
            case 27:stride=4;schema=66;break;
            // 13/20: decomp non usa il payload del record. Conservare solo offset
            // valido, senza attribuire una struttura inventata. 14 non ha maker.
            case 13:case 20:if(!claim(data,1,0))return false;continue;
            default:return false;
            }
            if(!items||!array(data,items,stride,schema))return false;
            words(data,items*stride);
            if(kind==10||kind==16)for(std::size_t j=0;j<items;++j){
                auto x=data+j*stride+(kind==10?0x10:0x18);
                std::uint32_t points=0,nn=0;
                if(!v.le32(x,nn)||!v.le32(x+4,points)||(!nn!=!points)||
                   !array(points,nn,12,37)||!ptr(x+4,points))return false;
                words(points,nn*12u);
            }
        }
        // Liste gruppi di nemici: indici della tabella precedente.
        std::uint32_t groups=0,nGroups=0;
        if(!list(0x5C,8,2,groups,nGroups))return false;
        words(groups,nGroups*8u);
        for(std::size_t i=0;i<nGroups;++i){
            std::uint32_t listAt=0,count=0;
            if(!list(groups+i*8,4,22,listAt,count))return false;
            words(listAt,count*4u);
            for(std::size_t j=0;j<count;++j){std::uint32_t k=0;if(!v.le32(listAt+j*4,k)||k>=n)return false;}
        }
        return true;
    }
    bool empty(std::size_t field){
        std::uint32_t n=0;if(!v.le32(field+4,n)||n)return false;
        return ptr(field,0);
    }
public:
    MissionBinPlanner(const void* data,std::size_t len):bytes(static_cast<const std::uint8_t*>(data)),size(len),v(data,len){}
    bool build(MissionBinPlan& out){
        if(size>64*1024*1024||!claim(0,0x220,1))return false;
        // CMission::setupFromBin indicizza g_profKModeSettings[13].
        std::uint32_t mode=0;if(!v.le32(0x20,mode)||mode>=13)return false;
        words(0,0x24);words(0x34,0x124-0x34);words(0x174,0x19C-0x174);words(0x21C,4);
        if(!resources()||!flat(0x3C,0x2C,21)||!tag()||!enemies()||!graph()||
           !flat(0x64,0x30,16)||!flat(0x6C,0x40,23)||!flat(0x74,0x60,24)||
           !lists(0x7C,0x90,10)||!lists(0x84,16,25)||!lists(0x8C,0x30,26)||!lists(0x94,0x30,26)||
           !pedestrians()||!talk()||!flat(0xAC,0x30,27)||!challenges()||!empty(0xBC)||
           !flat(0xC4,0xA0,28)||!lists(0xCC,0x40,23)||!flat(0xD4,0xCC,29,0x98,0xA0)||
           !playerPaths()||!recordings()||!flat(0xEC,16,30)||!deathWarps()||
           !flat(0xFC,0x40,31,0x2C)||!lists(0x104,0x10,32)||!flat(0x10C,0x10,33)||!flat(0x114,0x10,34)||
           !lists(0x11C,0x20,35)||!commands(0x174,false)||!commands(0x17C,false)||!commands(0x184,false)||!commands(0x18C,false)||!commands(0x194,true))return false;
        std::sort(p.words.begin(),p.words.end());
        std::vector<std::pair<std::size_t,std::size_t>> merged;
        for(auto r:p.words){if(!merged.empty()&&r.first<=merged.back().second)merged.back().second=std::max(merged.back().second,r.second);else merged.push_back(r);}
        p.words=std::move(merged);out=std::move(p);return true;
    }
};
inline bool mission_bin_plan(const void* data,std::size_t size,MissionBinPlan& out){
    return MissionBinPlanner(data,size).build(out);
}
inline bool normalize_mission_bin(const void* data,std::size_t size,const MissionBinPlan& plan,void* dest){
    View v(data,size);if(!dest||!v.fits(0,size))return false;
    std::memcpy(dest,data,size);
    for(auto r:plan.words){for(auto at=r.first;at<r.second;at+=4){
        std::uint32_t x=0;if(!v.le32(at,x))return false;std::memcpy(static_cast<std::uint8_t*>(dest)+at,&x,4);
    }}
    for(auto r:plan.halves)for(auto at=r.first;at<r.second;at+=2){std::uint16_t x=0;if(!v.le16(at,x))return false;std::memcpy(static_cast<std::uint8_t*>(dest)+at,&x,2);}
    for(auto r:plan.pointers){
        if(!v.fits(r.first,4)||(r.second&&!v.fits(r.second,1)))return false;
        std::memcpy(static_cast<std::uint8_t*>(dest)+r.first,&r.second,4);
    }
    return true;
}
} // namespace jet2::xbox360::disc
