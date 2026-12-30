// Canonicalizzazione delle cinque/sei lingue del TalkEvent prima del parser originale.
#pragma once
#include "Xbox360EventScene.hpp"
#include <array>
namespace jet2::xbox360::talk {
struct Layout {
    unsigned languages=0;
    size_t lines=0,pages=0,table=0,frames=0,text=0;
    std::array<size_t,6> first{},count{},pageFirst{},pageCount{},textFirst{},textEnd{};
};
inline bool layout(const void* bytes,size_t length,unsigned n,Layout& result) {
    if(!bytes || (n!=5 && n!=6) || length<(4+n)*4) return false;
    const auto* raw=static_cast<const uint8_t*>(bytes);
    disc::View v(bytes,length);
    Layout l{}; l.languages=n;l.table=(4+n)*4;
    for(unsigned i=0;i<n;++i) {
        uint32_t count=0;if(!v.le32((4+i)*4,count)||count>1024)return false;
        l.first[i]=l.lines;l.count[i]=count;
        if(count>SIZE_MAX-l.lines)return false;
        l.lines+=count;
    }
    if(!v.array(l.table,l.lines,20))return false;
    l.frames=l.table+l.lines*20;
    for(unsigned i=0;i<n;++i){
        l.pageFirst[i]=l.pages;
        for(size_t j=0;j<l.count[i];++j){
            uint32_t pages=0;
            if(!v.le32(l.table+4*(l.first[i]+j),pages)||pages==0||pages>1024||pages>SIZE_MAX-l.pages)return false;
            l.pages+=pages;l.pageCount[i]+=pages;
        }
    }
    if(!v.array(l.frames,l.pages,4))return false;
    l.text=l.frames+l.pages*4;
    if(l.pages>(length-l.text)/2)return false;
    size_t pos=l.text;
    for(unsigned i=0;i<n;++i){
        l.textFirst[i]=pos;
        for(size_t j=0;j<l.pageCount[i];++j){
            bool found=false;
            while(length-pos>=2){
                if(raw[pos]=='$'&&raw[pos+1]=='r'){pos+=2;found=true;break;}
                ++pos;
            }
            if(!found)return false;
        }
        l.textEnd[i]=pos;
    }
    // Come il riconoscimento del port PC, nessun'altra pagina dopo l'ultima
    // attesa. Le code di allineamento e i byte opachi restano intatti.
    while(length-pos>=2){if(raw[pos]=='$'&&raw[pos+1]=='r')return false;++pos;}
    result=l;return true;
}
inline bool dialogue(const void* bytes,size_t length,unsigned sourceLanguages,unsigned requested,
                     std::vector<uint8_t>& native,unsigned& language) {
    if(requested>5||(sourceLanguages!=5&&sourceLanguages!=6))return false;
    Layout l{};
    const auto* raw=static_cast<const uint8_t*>(bytes);
    std::vector<uint8_t> converted;
    if(sourceLanguages==5){
        if(!layout(bytes,length,5,l))return false;
        if(!eventdat::dialogue_native(bytes,length,converted))return false;
        language=requested==5?4:requested;
        if(!l.count[language]&&l.count[1])language=1;
    } else {
        if(!layout(bytes,length,6,l))return false;
        const unsigned keep[]={0,1,2,3,requested==5?5u:4u};
        std::vector<uint8_t> canonical;
        auto append=[&](size_t first,size_t end){canonical.insert(canonical.end(),raw+first,raw+end);};
        append(0,16);
        for(unsigned i:keep)append((4+i)*4,(5+i)*4);
        for(unsigned table=0;table<5;++table)
            for(unsigned i:keep){
                size_t at=l.table+4*(table*l.lines+l.first[i]);
                append(at,at+4*l.count[i]);
            }
        for(unsigned i:keep){
            size_t at=l.frames+4*l.pageFirst[i];
            append(at,at+4*l.pageCount[i]);
        }
        for(unsigned i:keep)append(l.textFirst[i],l.textEnd[i]);
        append(l.textEnd[5],length);
        if(!eventdat::dialogue_native(canonical.data(),canonical.size(),converted))return false;
        language=requested==5?4:requested;
        if(!l.count[keep[language]]&&l.count[1])language=1;
    }
    native.swap(converted);return true;
}
struct CameraRecord { size_t animation=0,animationBytes=0,input=0; };
inline bool camera_records(const void* bytes,size_t length,std::array<CameraRecord,4>& records) {
    disc::View v(bytes,length);
    std::array<CameraRecord,4> found{};
    size_t outer=16;
    for(size_t index=0;index<found.size();++index){
        auto& record=found[index];
        uint32_t base=0,outerBytes=0,next=0,animBytes=0,inputNext=0,inputBytes=0;
        if(!v.array(outer,3,16)||!v.le32(outer,base)||!v.le32(outer+8,outerBytes)||
           base!=outer+16||!v.fits(base,outerBytes))return false;
        const size_t groupEnd=base+outerBytes,animEntry=outer+32,anim=animEntry+16;
        if(!v.le32(animEntry+4,next)||!v.le32(animEntry+8,animBytes)||
           animBytes<20||anim>groupEnd||animBytes>groupEnd-anim||next>groupEnd-base)return false;
        const size_t inputEntry=base+next;
        if(inputEntry<anim+animBytes||inputEntry>groupEnd||groupEnd-inputEntry<16||
           !v.le32(inputEntry+4,inputNext)||!v.le32(inputEntry+8,inputBytes)||inputBytes<72)return false;
        const size_t input=inputEntry+16;
        if(inputBytes>groupEnd-input)return false;
        record={anim+8,animBytes,input+8};
        if(index+1<found.size()){
            if(inputNext>length-base)return false;
            const size_t nextOuter=base+inputNext;
            if(nextOuter<input+inputBytes||nextOuter<groupEnd)return false;
            outer=nextOuter;
        }
    }
    records=found;return true;
}
inline bool camera_input(const void* bytes,size_t length,size_t at,void* out,size_t outBytes) {
    if(!out||outBytes!=64)return false;
    disc::View v(bytes,length);
    if(!v.fits(at,outBytes))return false;
    for(size_t i=0;i<16;++i){
        uint32_t word=0;if(!v.le32(at+4*i,word))return false;
        std::memcpy(static_cast<uint8_t*>(out)+4*i,&word,4);
    }
    return true;
}
} // namespace jet2::xbox360::talk
