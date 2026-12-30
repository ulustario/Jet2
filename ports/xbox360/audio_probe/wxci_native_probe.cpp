// Prova reale WXCI/host storage. File numerico non musicale di 2051 byte.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
extern "C" bool xsdk_log_set_dbgprint(bool);
extern "C" void xsdk_log_write(const char*,...);
extern "C" void *wxCiGetInterface();
extern "C" void wxCiSetRootDir(char*);
extern "C" int wxCiGetFileSize(const char*);
extern "C" void *wxCiOpen(const char*,int,int);
extern "C" int wxCiReqRd(void*,int,void*);
extern "C" void wxCiExecServer();
extern "C" int wxCiGetStat(void*);
extern "C" int wxCiGetNumTr(void*);
extern "C" int wxCiTell(void*);
extern "C" int wxCiSeek(void*,int,int);
extern "C" void wxCiStopTr(void*);
extern "C" void wxCiClose(void*);
extern "C" void HostLogLine(const char *s) {xsdk_log_write("%s",s);}
void HostLog(const char *fmt,...) {
    char buf[512]; va_list ap;va_start(ap,fmt);vsnprintf(buf,sizeof buf,fmt,ap);va_end(ap);
    xsdk_log_write("%s",buf);
}
[[noreturn]] void HostFatal(const char *fmt,...) {
    char buf[512];va_list ap;va_start(ap,fmt);vsnprintf(buf,sizeof buf,fmt,ap);va_end(ap);
    xsdk_log_write("%s",buf);std::abort();
}
extern "C" void HostMissionBuiltFreed(void*) {HostFatal("unexpected mission lifetime");}
static int run() {
    const wchar_t root[]=L"game:/jet2_wxci_probe";
    const wchar_t file[]=L"game:/jet2_wxci_probe/sector.dat";
    if(!CreateDirectoryW(root,nullptr))return 1;
    bool created=false;
    void *slot=nullptr;
    auto end=[&](int result) {
        if(slot)wxCiClose(slot);
        bool ok=true;
        if(created)ok=DeleteFileW(file);
        ok=RemoveDirectoryW(root)&&ok;
        return result?result:ok?0:99;
    };
    if(!SetEnvironmentVariableA("JSRF_DATA","game:/jet2_wxci_probe"))return end(2);
    HANDLE f=CreateFileW(file,GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    if(f==INVALID_HANDLE_VALUE)return end(3);
    created=true;
    unsigned char data[2051]{};
    for(unsigned i=0;i<sizeof(data);i++)data[i]=(unsigned char)(i*13+1);
    DWORD done=0;
    bool ok=WriteFile(f,data,sizeof(data),&done,nullptr)&&done==sizeof(data);
    ok=CloseHandle(f)&&ok;
    if(!ok)return end(4);
    if(!wxCiGetInterface())return end(5);
    char path[]="D:\\";
    wxCiSetRootDir(path);
    if(wxCiGetFileSize("sector.dat")!=2051)return end(6);
    slot=wxCiOpen("sector.dat",0,0);
    if(!slot)return end(7);
    unsigned char buf[2052];
    memset(buf,0x7d,sizeof buf);
    if(wxCiReqRd(slot,1,buf)!=1||wxCiGetStat(slot)!=2)return end(8);
    wxCiExecServer();
    if(wxCiGetStat(slot)!=1||wxCiTell(slot)!=1||wxCiGetNumTr(slot)!=2048||
       memcmp(buf,data,2048)||buf[2048]!=0x7d)return end(9);
    memset(buf,0x7d,sizeof buf);
    if(wxCiReqRd(slot,1,buf)!=1)return end(10);
    wxCiExecServer();
    if(wxCiGetStat(slot)!=1||wxCiTell(slot)!=2||wxCiGetNumTr(slot)!=2048||
       memcmp(buf,data+2048,3)||buf[2048]!=0x7d)return end(11);
    for(unsigned i=3;i<2048;i++)if(buf[i]!=0)return end(12);
    if(wxCiSeek(slot,0,0)!=0||wxCiReqRd(slot,1,buf)!=1)return end(13);
    wxCiStopTr(slot);
    wxCiExecServer();
    if(wxCiGetStat(slot)!=0||wxCiTell(slot)!=0)return end(14);
    return end(0);
}
int main() {
    xsdk_log_set_dbgprint(true);
    int rc=run();
    xsdk_log_write("JET2_WXCI_NATIVE_PROBE_%s rc=%d",rc?"FAIL":"PASS",rc);
    return rc;
}
