#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <sys/stat.h>
#include <cerrno>

static int run_fixture(const wchar_t* folder) {
    auto fail=[](const char* label) { std::printf("XENON_FS FAIL %s last=%u\n", label, GetLastError()); return 1; };
    if (!CreateDirectoryW(folder,nullptr)) return fail("new fixture folder");
    const std::wstring name=std::wstring(folder)+L"/probe.bin", copy=std::wstring(folder)+L"/copy.bin",
        pattern=std::wstring(folder)+L"/*.bin";
    HANDLE file=CreateFileW(name.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    auto clean=[&]{
        if(file!=INVALID_HANDLE_VALUE){CloseHandle(file); file=INVALID_HANDLE_VALUE;}
        DeleteFileW(name.c_str()); DeleteFileW(copy.c_str()); RemoveDirectoryW(folder);
    };
    auto bad=[&](const char* label){auto r=fail(label); clean(); return r;};
    if(file==INVALID_HANDLE_VALUE) return bad("open");
    const unsigned char bytes[]={0x10,0x24,0x57,0xff,0x30,0x77,0x09};
    unsigned char got[7]{};
    DWORD done=0;
    if(!WriteFile(file,bytes,sizeof(bytes),&done,nullptr)||done!=sizeof(bytes)||!FlushFileBuffers(file)) return bad("write/flush");
    LARGE_INTEGER size{},offset{};
    if(!GetFileSizeEx(file,&size)||size.QuadPart!=7) return bad("size");
    DWORD high=0xdeadbeef;
    if(GetFileSize(file,&high)!=7||high!=0)return bad("size LowPart/HighPart");
    LONG seek_high=0;
    if(SetFilePointer(file,1,&seek_high,FILE_BEGIN)!=1||seek_high!=0)return bad("seek LowPart/HighPart");
    offset.QuadPart=1;
    if(!SetFilePointerEx(file,offset,nullptr,FILE_BEGIN)) return bad("seek");
    OVERLAPPED at{};
    at.Offset=4;
    if(!ReadFile(file,got,3,&done,&at)||done!=3||memcmp(got,bytes+4,3)) return bad("pread");
    if(!ReadFile(file,got,3,&done,nullptr)||done!=3||memcmp(got,bytes+1,3)) return bad("cursor independent");
    at.OffsetHigh=0xffffffff;
    if(ReadFile(file,got,1,&done,&at)||done||GetLastError()!=ERROR_INVALID_PARAMETER) return bad("offset overflow");
    at={}; at.Offset=3;
    const unsigned char change=0xc4;
    if(!WriteFile(file,&change,1,&done,&at)||done!=1) return bad("pwrite");
    offset.QuadPart=4;
    if(!SetFilePointerEx(file,offset,nullptr,FILE_BEGIN)||!SetEndOfFile(file)||!GetFileSizeEx(file,&size)||size.QuadPart!=4)
        return bad("truncate");
    HANDLE duplicate=nullptr;
    if(!DuplicateHandle(GetCurrentProcess(),file,GetCurrentProcess(),&duplicate,0,FALSE,DUPLICATE_SAME_ACCESS))
        return bad("duplicate handle");
    if(!CloseHandle(file)){CloseHandle(duplicate);return bad("close");}
    file=duplicate;
    offset.QuadPart=0;
    if(!SetFilePointerEx(file,offset,nullptr,FILE_BEGIN)||!ReadFile(file,got,3,&done,nullptr)||
       done!=3||memcmp(got,bytes,3))return bad("read duplicate after original close");
    if(!CloseHandle(file))return bad("close duplicate");
    file=INVALID_HANDLE_VALUE;
    if(!CopyFileW(name.c_str(),copy.c_str(),TRUE))return bad("copy");
    if(CopyFileW(name.c_str(),copy.c_str(),TRUE))return bad("copy fail if exists");
    WIN32_FIND_DATAW entry{};
    HANDLE find=FindFirstFileW(pattern.c_str(),&entry);
    if(find==INVALID_HANDLE_VALUE)return bad("find");
    unsigned entries=0;
    do { if(entry.nFileSizeLow!=4){FindClose(find);return bad("find length");} ++entries; } while(FindNextFileW(find,&entry));
    if(!FindClose(find)||entries!=2)return bad("find count");
    FILE* stream=HostOpen(copy.c_str(),L"rb");
    if(!stream)return bad("stdio");
    const auto count=fread(got,1,sizeof(got),stream);
    fclose(stream);
    if(count!=4 || memcmp(got,bytes,3)||got[3]!=change)return bad("content");
    clean();
    return 0;
}
int run_filesystem_probe() {
#ifdef JET2_FS_HOST_TEST
    const wchar_t* folder=L"jet2_fs_probe";
#else
    const wchar_t* folder=L"game:/jet2_fs_probe";
#endif
    char exe[260]{};
    if (!GetModuleFileNameA(nullptr,exe,sizeof(exe)) || strncmp(exe,"game:\\",6)) {
        std::puts("XENON_FS FAIL executable path");
        return 1;
    }
    const int result=run_fixture(folder);
    if(!result) std::puts("XENON_FS PASS: Win32 create/read/pread/write/pwrite, offset guard, truncate, copy, enumerate, stdio");
    return result;
}
#ifndef JET2_INTEGRATED_PROBE
int main(){return run_filesystem_probe();}
#endif
