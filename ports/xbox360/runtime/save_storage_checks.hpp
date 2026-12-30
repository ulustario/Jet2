#pragma once
#include <windows.h>
#include <cstring>
#include <cstdio>

extern "C" DWORD __stdcall XCreateSaveGame(const char*,const char16_t*,DWORD,DWORD,char*,UINT);
extern "C" DWORD __stdcall XDeleteSaveGame(const char*,const char16_t*);
extern "C" HANDLE __stdcall XCalculateSignatureBegin(DWORD);
extern "C" DWORD __stdcall XCalculateSignatureUpdate(HANDLE,const BYTE*,ULONG);
extern "C" DWORD __stdcall XCalculateSignatureEnd(HANDLE,unsigned*);
extern "C" int __cdecl HostSignatureCompare(const void*,const void*,size_t);
extern "C" DWORD __stdcall XMountMUA(DWORD,DWORD,char*);
extern "C" DWORD __stdcall XUnmountMU(DWORD,DWORD);

namespace jet2::xbox360::test {
// Richiede JSRF_SAVE configurato in una cartella nuova da storage_probe.
inline int save_check() {
    constexpr char16_t mainTitle[]=u"JSRF Game Save Data";
    constexpr char16_t graffiti[]=u"GRAFFITI001";
    char path[260]{};
    char short_path[2]{};
    if(XCreateSaveGame("U:\\", mainTitle,OPEN_EXISTING,0,path,sizeof(path))!=ERROR_FILE_NOT_FOUND)return 30;
    if(XCreateSaveGame("U:\\", mainTitle,OPEN_ALWAYS,0,short_path,sizeof(short_path))!=ERROR_INVALID_PARAMETER)return 31;
    if(XCreateSaveGame("U:\\", mainTitle,OPEN_ALWAYS,0,path,sizeof(path))||strcmp(path,"U:\\"))return 32;
    auto create=[](const char* path){
        HANDLE h=CreateFileA(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
        if(h==INVALID_HANDLE_VALUE)return false;
        const BYTE content[]={1,2,3};
        DWORD done=0;
        bool ok=HostWriteFile(h,content,sizeof(content),&done,nullptr)&&done==sizeof(content);
        CloseHandle(h);return ok;
    };
    if(!create("U:\\JSRFDATA.SAV"))return 33;
    if(XCreateSaveGame("U:\\",mainTitle,OPEN_EXISTING,0,path,sizeof(path)))return 34;
    if(XCreateSaveGame("U:\\",mainTitle,CREATE_NEW,0,path,sizeof(path))!=ERROR_ALREADY_EXISTS)return 35;
    if(XDeleteSaveGame("U:\\",mainTitle))return 36;
    if(XCreateSaveGame("U:\\",mainTitle,OPEN_EXISTING,0,path,sizeof(path))!=ERROR_FILE_NOT_FOUND)return 37;
    if(XCreateSaveGame("U:\\",graffiti,OPEN_ALWAYS,0,path,sizeof(path))||
       strcmp(path,"U:\\$graffiti\\GRAFFITI001\\"))return 38;
    if(!create("U:\\$graffiti\\GRAFFITI001\\save.dat")||
       !create("U:\\$graffiti\\GRAFFITI001\\SaveImage.xbx"))return 39;
    if(XCreateSaveGame("U:\\",graffiti,OPEN_EXISTING,0,path,sizeof(path)))return 40;
    if(XDeleteSaveGame("U:\\",graffiti))return 41;
    if(XCreateSaveGame("U:\\",graffiti,OPEN_EXISTING,0,path,sizeof(path))!=ERROR_FILE_NOT_FOUND)return 42;
    if(XMountMUA(0,0,nullptr)!=ERROR_DEVICE_NOT_CONNECTED||
       XUnmountMU(0,0)!=ERROR_DEVICE_NOT_CONNECTED)return 43;
    if(XCalculateSignatureBegin(1)!=INVALID_HANDLE_VALUE)return 44;
    HANDLE h=XCalculateSignatureBegin(0);
    if(h==INVALID_HANDLE_VALUE||!h)return 45;
    const BYTE abc[]={'a','b','c'};
    if(XCalculateSignatureUpdate(h,abc,1)||XCalculateSignatureUpdate(h,abc+1,2))return 46;
    // Buffer deliberatamente disallineato: output è un formato di byte LE.
    alignas(4) unsigned char storage[22]{};
    auto* out=storage+1;
    if(XCalculateSignatureEnd(h,reinterpret_cast<unsigned*>(out)))return 47;
    constexpr unsigned char expected[]={0x51,0xdc,0x33,0x6a,0xbe,0xda,0x33,0x69,
       0x2b,0xd9,0x33,0x68,0x98,0xd7,0x33,0x67,0x9d,0xe2,0x33,0x6e};
    if(memcmp(out,expected,20)||storage[0]||storage[21]||HostSignatureCompare(out,expected,20))return 48;
    out[0]^=1;
    if(!HostSignatureCompare(out,expected,20))return 49;
    h=XCalculateSignatureBegin(0);
    if(h==INVALID_HANDLE_VALUE||XCalculateSignatureEnd(h,nullptr))return 50;
    std::puts("XENON_SAVE PASS: local title paths, actual save existence/delete, MU unsupported, LE Jet2 signature");
    return 0;
}
}
