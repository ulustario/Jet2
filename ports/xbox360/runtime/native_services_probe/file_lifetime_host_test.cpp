// Linux only: deterministic in-flight close race at native read syscall boundary.
// Entire native services archive real; no mocks of CloseHandle/ReadFile or ownership.
#include <windows.h>
#include <atomic>
#include <thread>
#include <cassert>
#include <cstring>
#include <cstdio>
#include <unistd.h>

namespace {
std::atomic<bool> entered{false}, proceed{false};
thread_local bool intercept=false;
}
extern "C" ssize_t __real_read(int,void*,size_t);
extern "C" ssize_t __wrap_read(int fd,void* out,size_t bytes) {
    if(intercept){
        intercept=false;
        entered=true;
        while(!proceed.load())std::this_thread::yield();
    }
    return __real_read(fd,out,bytes);
}
static HANDLE create(const wchar_t* name,unsigned char value){
    HANDLE h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return h;
    DWORD done=0;
    assert(WriteFile(h,&value,1,&done,nullptr)&&done==1);
    LONG high=0;assert(SetFilePointer(h,0,&high,FILE_BEGIN)==0&&high==0);
    return h;
}
int main(){
    for(unsigned iteration=0;iteration<30;iteration++){
        entered=false;proceed=false;
        HANDLE old=create(L"lease_a.bin",0x91);
        assert(old!=INVALID_HANDLE_VALUE);
        unsigned char received=0;DWORD done=0;BOOL ok=0;
        std::thread reader([&]{
            intercept=true;
            ok=ReadFile(old,&received,1,&done,nullptr);
        });
        while(!entered.load())std::this_thread::yield();
        // I/O has acquired a lease but has not called read yet. Closing
        // removes handle table slot; opening another file can recycle that
        // slot but cannot recycle the fd still leased by the reader.
        assert(CloseHandle(old));
        HANDLE next=create(L"lease_b.bin",0x35);
        assert(next!=INVALID_HANDLE_VALUE);
        proceed=true;
        reader.join();
        assert(ok&&done==1&&received==0x91);
        unsigned char other=0;
        assert(ReadFile(next,&other,1,&done,nullptr)&&done==1&&other==0x35);
        assert(CloseHandle(next));
        assert(DeleteFileW(L"lease_a.bin")&&DeleteFileW(L"lease_b.bin"));
    }
    std::puts("PASS: 30 deterministic concurrent CloseHandle/read + descriptor reuse races");
}
