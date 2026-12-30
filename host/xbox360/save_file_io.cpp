#include <windows.h>
#include "../../src/JSRF/Files/Xbox360SaveCodec.hpp"
#include <memory>
#include <new>
#include <string>

std::wstring HostMainSavePath(const char* gamePath);
extern "C" HANDLE XCalculateSignatureBegin(DWORD);
extern "C" DWORD XCalculateSignatureUpdate(HANDLE,const BYTE*,ULONG);
extern "C" DWORD XCalculateSignatureEnd(HANDLE,unsigned*);

namespace {
using namespace jet2::xbox360::save;
constexpr DWORD signature_bytes=20;
bool signature_for(const std::uint8_t* payload,unsigned char* signature) {
    HANDLE handle=XCalculateSignatureBegin(0);
    if(handle==INVALID_HANDLE_VALUE||!handle)return false;
    if(XCalculateSignatureUpdate(handle,payload,file_bytes)!=ERROR_SUCCESS){
        XCalculateSignatureEnd(handle,nullptr);return false;
    }
    return XCalculateSignatureEnd(handle,reinterpret_cast<unsigned*>(signature))==ERROR_SUCCESS;
}
// 1 valido, 0 assente, -1 danneggiato o errore I/O. Non pubblica dati parziali.
int read_checked(const std::wstring& path,std::uint8_t* payload) {
    if(path.empty()||!payload)return -1;
    HANDLE h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(h==INVALID_HANDLE_VALUE){
        const auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND?0:-1;
    }
    LARGE_INTEGER size{};
    DWORD done=0;
    alignas(4) unsigned char stored[signature_bytes]{},expected[signature_bytes]{};
    bool ok=GetFileSizeEx(h,&size)&&size.QuadPart==static_cast<LONGLONG>(file_bytes+signature_bytes)&&
        ReadFile(h,stored,signature_bytes,&done,nullptr)&&done==signature_bytes&&
        ReadFile(h,payload,file_bytes,&done,nullptr)&&done==file_bytes;
    if(!CloseHandle(h))ok=false;
    if(!ok||!signature_for(payload,expected)||std::memcmp(stored,expected,signature_bytes)||
       !valid_disk_payload(payload,file_bytes))return -1;
    return 1;
}
}
extern "C" int HostCheckSaveFile(const char* path,unsigned bytes) {
    using namespace jet2::xbox360::save;
    if(bytes!=file_bytes)return -1;
    std::unique_ptr<std::uint8_t[]> payload(new(std::nothrow) std::uint8_t[file_bytes]);
    if(!payload)return -1;
    return read_checked(HostMainSavePath(path),payload.get());
}
extern "C" int HostReadSaveFile(const char* path,void* native,unsigned bytes) {
    using namespace jet2::xbox360::save;
    if(!native||bytes!=file_bytes)return FALSE;
    std::unique_ptr<std::uint8_t[]> payload(new(std::nothrow) std::uint8_t[file_bytes]);
    if(!payload||read_checked(HostMainSavePath(path),payload.get())!=1||
       !convert_file_header(payload.get(),file_bytes,Order::Little,native_order()))return FALSE;
    std::memcpy(native,payload.get(),file_bytes);return TRUE;
}
extern "C" int HostWriteSaveFile(const char* path,const void* native,unsigned bytes) {
    using namespace jet2::xbox360::save;
    if(!native||bytes!=file_bytes)return FALSE;
    const auto name=HostMainSavePath(path);
    if(name.empty())return FALSE;
    std::unique_ptr<std::uint8_t[]> payload(new(std::nothrow) std::uint8_t[file_bytes]);
    if(!payload)return FALSE;
    std::memcpy(payload.get(),native,file_bytes);
    if(!convert_file_header(payload.get(),file_bytes,native_order(),Order::Little)||
       !valid_disk_payload(payload.get(),file_bytes))return FALSE;
    alignas(4) unsigned char signature[signature_bytes]{};
    if(!signature_for(payload.get(),signature))return FALSE;
    // Non cancellare il salvataggio valido precedente se scrittura/flush fallisce.
    // Una temporanea preesistente non è nostra: non sovrascriverla.
    const std::wstring temporary=name+L".tmp";
    HANDLE h=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return FALSE;
    DWORD done=0;
    bool ok=WriteFile(h,signature,signature_bytes,&done,nullptr)&&done==signature_bytes&&
        WriteFile(h,payload.get(),file_bytes,&done,nullptr)&&done==file_bytes&&FlushFileBuffers(h);
    if(!CloseHandle(h))ok=false;
    if(ok)ok=MoveFileExW(temporary.c_str(),name.c_str(),MOVEFILE_REPLACE_EXISTING)!=FALSE;
    if(!ok)DeleteFileW(temporary.c_str()); // solo la temporanea appena creata da noi
    return ok?TRUE:FALSE;
}
