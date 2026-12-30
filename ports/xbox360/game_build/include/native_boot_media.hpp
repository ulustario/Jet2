#pragma once
#include <xtl.h>
#include "native_boot_font.hpp"
#include <cstdio>

extern "C" void jet2_core_log(const char*);

namespace jet2::xbox360 {
// Gli stessi percorsi del motore passano attraverso HostCreateFile. Nessuna
// cartella di sistema o di salvataggio viene creata per cercare i dati.
inline int check_boot_media() {
    struct Resource {const char* path; DWORD minimum;};
    constexpr Resource required[]={
        {"D:\\Media\\Font\\TNRoman.bin",boot_font_file_bytes},
        {"A:\\Media\\Progress\\Progress.dat",16},
        {"D:\\Media\\Font\\jetfont.dat",16},
        {"D:\\Media\\Sounds\\SE\\se_sys.dat",16}
    };
    struct Metric {float u,v,width; std::uint32_t unused_0x0C;};
    auto error=[](int code,const char* path,const char* why) {
        char msg[168];
        std::snprintf(msg,sizeof msg,"JET2_MEDIA ERROR %d: %s (%s)",code,path,why);
        jet2_core_log(msg);
        return code;
    };
    for(const auto& item:required) {
        HANDLE file=CreateFileA(item.path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)return error(24,item.path,"open");
        DWORD high=0;
        const DWORD size=GetFileSize(file,&high);
        const char* invalid=nullptr;
        if(high||size==0xFFFFFFFF||size<item.minimum)invalid="size";
        else if(&item==required) {
            // Si legge solo il prefisso usato da BuildFont, anche se il file
            // contiene dati aggiuntivi. Gli altri parser restano nei loader.
            std::uint8_t prefix[boot_font_file_bytes];
            Metric glyphs[boot_font_glyph_count];
            DWORD done=0;
            if(!ReadFile(file,prefix,sizeof prefix,&done,nullptr)||done!=sizeof prefix)invalid="read";
            else if(!decode_boot_font_metrics(glyphs,prefix,done))invalid="metrics";
        }
        if(!CloseHandle(file))return error(26,item.path,"close");
        if(invalid)return error(25,item.path,invalid);
    }
    jet2_core_log("JET2_MEDIA READY: boot font metrics and startup file sizes");
    return 0;
}
}
