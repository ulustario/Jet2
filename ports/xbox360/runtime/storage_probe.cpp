#include <windows.h>
#include "../../../host/xbox360/storage_route.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
extern "C" HANDLE __stdcall CreateFileA(const char*,DWORD,DWORD,SECURITY_ATTRIBUTES*,DWORD,DWORD,HANDLE);
extern "C" BOOL __stdcall HostReadFile(HANDLE,void*,DWORD,DWORD*,OVERLAPPED*);
extern "C" BOOL __stdcall HostWriteFile(HANDLE,const void*,DWORD,DWORD*,OVERLAPPED*);
extern "C" BOOL __stdcall HostGetDiskFreeSpaceEx(const char*,ULARGE_INTEGER*,ULARGE_INTEGER*,ULARGE_INTEGER*);
extern "C" void* HostDiscFileWhole(const char*,unsigned*);
extern "C" void HostDiscFileFree(void*);
#include "save_storage_checks.hpp"
#include "save_file_checks.hpp"

namespace {
constexpr char root[]="game:/jet2_storage_probe";
constexpr wchar_t rootW[]=L"game:/jet2_storage_probe";
constexpr wchar_t mediaW[]=L"game:/jet2_storage_probe/Media";
constexpr wchar_t native_file[]=L"game:/jet2_storage_probe/Media/sample.bin";
constexpr unsigned char fixture[]={0x90,0xac,0x33,0x0d,0x11};

int run_fixture(){
    using namespace jet2::xbox360;
    const auto alias=storage_route("a:\\Media\\sample.bin");
    if(alias.root!=StorageRoot::Data||alias.relative!="Media/sample.bin"||
       storage_route("D:\\..\\outside").root!=StorageRoot::Unsupported||
       storage_route("D:\\$net\\foo").root!=StorageRoot::Unsupported||
       storage_route("hdd:\\path\\file").relative!="hdd:/path/file")return 1;
    if(!CreateDirectoryW(rootW,nullptr))return 2; // non toccare cartella esistente
    if(!CreateDirectoryW(mediaW,nullptr)){RemoveDirectoryW(rootW);return 3;}
    auto cleanup=[]{
        DeleteFileW(native_file);
        DeleteFileW(L"game:/jet2_storage_probe/save/save.bin");
        DeleteFileW(L"game:/jet2_storage_probe/save/JSRFDATA.SAV");
        DeleteFileW(L"game:/jet2_storage_probe/save/JSRFDATA.SAV.tmp");
        DeleteFileW(L"game:/jet2_storage_probe/save/graffiti/GRAFFITI001/save.dat");
        DeleteFileW(L"game:/jet2_storage_probe/save/graffiti/GRAFFITI001/SaveImage.xbx");
        RemoveDirectoryW(L"game:/jet2_storage_probe/save/graffiti/GRAFFITI001");
        RemoveDirectoryW(L"game:/jet2_storage_probe/save/graffiti");
        DeleteFileW(L"game:/jet2_storage_probe/save/cache/cache.bin");
        RemoveDirectoryW(L"game:/jet2_storage_probe/save/cache");
        RemoveDirectoryW(L"game:/jet2_storage_probe/save");
        RemoveDirectoryW(mediaW);
        RemoveDirectoryW(rootW);
    };
    auto fail=[&](int code){cleanup();return code;};
    if(!SetEnvironmentVariableA("JSRF_DATA",root)||!SetEnvironmentVariableA("JSRF_SAVE","game:/jet2_storage_probe/save"))return fail(4);
    HANDLE file=CreateFileW(native_file,GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    if(file==INVALID_HANDLE_VALUE)return fail(5);
    DWORD done=0;
    bool ok=WriteFile(file,fixture,sizeof(fixture),&done,nullptr)&&done==sizeof(fixture);
    CloseHandle(file);
    if(!ok)return fail(6);
    for(const char* aliasPath:{"D:\\Media\\sample.bin","A:/Media/sample.bin","D:\\$disc\\Media\\sample.bin"}) {
        file=CreateFileA(aliasPath,GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        if(file==INVALID_HANDLE_VALUE)return fail(7);
        unsigned char got[sizeof(fixture)]{};
        ok=HostReadFile(file,got,sizeof(got),&done,nullptr)&&done==sizeof(got)&&!memcmp(got,fixture,sizeof(got));
        CloseHandle(file);
        if(!ok)return fail(8);
    }
    unsigned size=0;
    void* whole=HostDiscFileWhole("D:\\Media\\sample.bin",&size);
    if(!whole||size!=sizeof(fixture)||memcmp(whole,fixture,sizeof(fixture))) {
        HostDiscFileFree(whole);return fail(9);
    }
    HostDiscFileFree(whole);
    if(!SetFileAttributesW(native_file,FILE_ATTRIBUTE_READONLY)||
       !(GetFileAttributesW(native_file)&FILE_ATTRIBUTE_READONLY)||
       !SetFileAttributesW(native_file,FILE_ATTRIBUTE_NORMAL)||
       (GetFileAttributesW(native_file)&FILE_ATTRIBUTE_READONLY))return fail(15);
    for(const char* writePath:{"U:\\save.bin","Z:\\cache.bin"}) {
        file=CreateFileA(writePath,GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
        if(file==INVALID_HANDLE_VALUE)return fail(10);
        ok=HostWriteFile(file,fixture,sizeof(fixture),&done,nullptr)&&done==sizeof(fixture);
        CloseHandle(file);
        if(!ok)return fail(11);
    }
    for(const char* invalid:{"D:\\..\\outside","D:\\$net\\bad"}) {
        file=CreateFileA(invalid,GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        if(file!=INVALID_HANDLE_VALUE){CloseHandle(file);return fail(12);}
    }
    const int save_result=test::save_check();
    if(save_result)return fail(save_result);
    const int file_result=test::save_file_check();
    if(file_result)return fail(file_result);
    ULARGE_INTEGER available{},total{},free{};
    if(!HostGetDiskFreeSpaceEx("U:\\",&available,&total,&free)||!total.QuadPart||
       available.QuadPart>free.QuadPart||free.QuadPart>total.QuadPart)return fail(14);
    if((uint64_t(total.u.HighPart)<<32|total.u.LowPart)!=total.QuadPart ||
       (uint64_t(available.u.HighPart)<<32|available.u.LowPart)!=available.QuadPart)return fail(16);
    std::printf("storage native bytes: available=%llu total=%llu free=%llu\n",
       (unsigned long long)available.QuadPart,(unsigned long long)total.QuadPart,(unsigned long long)free.QuadPart);
    cleanup();
    return 0;
}
}
int run_storage_probe(){
#ifdef JET2_STORAGE_HOST_TEST
    if(mkdir("game:",0755)!=0)return 21;
#endif
    const int result=run_fixture();
    SetEnvironmentVariableA("JSRF_DATA",nullptr);
    SetEnvironmentVariableA("JSRF_SAVE",nullptr);
#ifdef JET2_STORAGE_HOST_TEST
    rmdir("game:");
#endif
    if(result)std::printf("XENON_STORAGE FAIL %d error=%u\n",result,GetLastError());
    else std::puts("XENON_STORAGE PASS: game drive routing, actual file read/write, virtual whole file, disk capacity");
    return result;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_storage_probe();}
#endif
