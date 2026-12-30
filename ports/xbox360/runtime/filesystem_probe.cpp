#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <sys/stat.h>
#include <cerrno>
#include <atomic>
#include <cstdlib>
#include "../../../src/JSRF/Files/Xbox360FileRead.hpp"

#ifdef JET2_XBOX360_TARGET
struct Completion {
    unsigned calls=0;
    DWORD error=0,bytes=0,thread=0;
};
extern "C" BOOL __stdcall HostTrySuspendAlertableThread(HANDLE thread);
struct AlertableWorker {
    HANDLE started=nullptr,finished=nullptr;
    std::atomic<unsigned> observed{0};
};
static DWORD WINAPI alertable_worker(void* opaque) {
    auto* w=static_cast<AlertableWorker*>(opaque);
    SetEvent(w->started);
    for (;;) {
        if(WaitForSingleObjectEx(w->finished,1,TRUE)==WAIT_OBJECT_0)return 9;
        w->observed.fetch_add(1,std::memory_order_relaxed);
    }
}
static bool alertable_fixture() {
    AlertableWorker w;
    w.started=CreateEventA(nullptr,TRUE,FALSE,nullptr);
    w.finished=CreateEventA(nullptr,TRUE,FALSE,nullptr);
    if(!w.started||!w.finished)return false;
    HANDLE t=CreateThread(nullptr,0,alertable_worker,&w,0,nullptr);
    if(!t)return false;
    bool ok=WaitForSingleObject(w.started,1000)==WAIT_OBJECT_0&&HostTrySuspendAlertableThread(t);
    if(ok){
        const auto count=w.observed.load();
        Sleep(5);
        ok=w.observed.load()==count;
        if(ResumeThread(t)!=1)ok=false;
    }
    SetEvent(w.finished);
    DWORD code=0;
    if(WaitForSingleObject(t,1000)!=WAIT_OBJECT_0)std::abort();
    ok=ok&&GetExitCodeThread(t,&code)&&code==9;
    CloseHandle(t);CloseHandle(w.started);CloseHandle(w.finished);
    return ok;
}
static void CALLBACK completed(DWORD error,DWORD bytes,OVERLAPPED* ov) {
    auto* c=static_cast<Completion*>(ov->hEvent);
    ++c->calls;c->error=error;c->bytes=bytes;c->thread=GetCurrentThreadId();
}
#endif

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
#ifdef JET2_XBOX360_TARGET
    Completion completion{};
    OVERLAPPED ov{};
    ov.Offset=5;ov.hEvent=&completion;
    if(!ReadFileEx(file,got,3,&ov,completed)||completion.calls||ov.hEvent!=&completion)
        return bad("async read queue");
    SleepEx(0,FALSE);
    if(completion.calls||SleepEx(10,TRUE)!=WAIT_IO_COMPLETION||
       completion.calls!=1||completion.error||completion.bytes!=2||completion.thread!=GetCurrentThreadId()||
       memcmp(got,bytes+5,2))return bad("async partial completion");
    if(!GetOverlappedResult(file,&ov,&done,FALSE)||done!=2)return bad("async result");
    namespace fr=jet2::xbox360::file_read;
    uint32_t logical=0;
    if(!fr::size(7,0,logical)||logical!=7||fr::size(0,0,logical)||fr::size(1,1,logical)||
        fr::size(0x80000000u,0,logical)||fr::complete(3,ov.Internal,ov.InternalHigh)||
        !fr::complete(2,ov.Internal,ov.InternalHigh))return bad("native logical length guards");
    OVERLAPPED whole{};
    unsigned char all[7]{};
    if(!ReadFile(file,all,7,&done,&whole)||!fr::complete(7,whole.Internal,whole.InternalHigh)||
        memcmp(all,bytes,7))return bad("native exact length");
    std::puts("XENON_FILE_LOGICAL PASS: 32-bit file size, partial rejection, exact logical bytes");
    ov={};ov.Offset=7;ov.hEvent=&completion;
    if(!ReadFileEx(file,got,3,&ov,completed)||completion.calls!=1||
       SleepEx(10,TRUE)!=WAIT_IO_COMPLETION||completion.calls!=2||
       completion.error!=ERROR_HANDLE_EOF||completion.bytes!=0)
        return bad("async EOF completion");
    if(GetOverlappedResult(file,&ov,&done,FALSE)||done||GetLastError()!=ERROR_HANDLE_EOF)
        return bad("async EOF result");
    if(ReadFileEx(file,got,1,nullptr,completed)||GetLastError()!=ERROR_INVALID_PARAMETER)
        return bad("async null overlapped");
    if(ReadFileEx(file,got,1,&ov,nullptr)||GetLastError()!=ERROR_INVALID_PARAMETER)
        return bad("async null callback");
    if(!alertable_fixture()) return bad("cooperative alertable suspension");
    std::puts("XENON_ASYNC PASS: partial/EOF callback, caller thread, overlapped result, cooperative pause");
#endif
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
