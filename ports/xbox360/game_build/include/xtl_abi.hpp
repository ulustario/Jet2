#pragma once
// Tipi di scambio Xbox a 32 bit. Sono dichiarazioni, non emulazione delle API.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdarg>

#include "xtl_calling.hpp"
using BYTE = std::uint8_t;
using UCHAR = std::uint8_t;
using WORD = std::uint16_t;
using WCHAR = std::uint16_t;
using USHORT = std::uint16_t;
using SHORT = std::int16_t;
using DWORD = std::uint32_t;
using UINT = std::uint32_t;
using ULONG = std::uint32_t;
using BOOL = std::int32_t;
using HRESULT = std::int32_t;
using LONG = std::int32_t;
using INT = std::int32_t;
using LONGLONG = std::int64_t;
using ULONGLONG = std::uint64_t;
using LONG_PTR = std::intptr_t;
using INT_PTR = std::intptr_t;
using ULONG_PTR = std::uintptr_t;
using DWORD_PTR = std::uintptr_t;
using UINT_PTR = std::uintptr_t;
using SIZE_T = std::size_t;
using CHAR = char;
using FLOAT = float;
using PVOID = void*;
using LPVOID = void*;
using LPCVOID = const void*;
using HANDLE = void*;
struct HWND__;
using HWND = HWND__*;
using HINSTANCE = void*;
using LPSTR = char*;
using LPCSTR = const char*;
using LPCWSTR = const WCHAR*;
using LPBYTE = BYTE*;
using LPDWORD = DWORD*;
inline constexpr BOOL FALSE=0, TRUE=1;
inline constexpr HRESULT S_OK=0, S_FALSE=1;
inline constexpr HRESULT E_NOTIMPL=static_cast<HRESULT>(0x80004001u);
inline constexpr HRESULT E_NOINTERFACE=static_cast<HRESULT>(0x80004002u);
inline constexpr HRESULT E_FAIL=static_cast<HRESULT>(0x80004005u);
inline constexpr HRESULT E_UNEXPECTED=static_cast<HRESULT>(0x8000ffffu);
inline constexpr HRESULT E_PENDING=static_cast<HRESULT>(0x8000000au);
inline constexpr HRESULT E_OUTOFMEMORY=static_cast<HRESULT>(0x8007000eu);
inline constexpr HRESULT CO_E_NOTINITIALIZED=static_cast<HRESULT>(0x800401f0u);
inline constexpr HRESULT E_INVALIDARG=static_cast<HRESULT>(0x80070057u);
inline constexpr HRESULT TYPE_E_BUFFERTOOSMALL=static_cast<HRESULT>(0x80028016u);
inline constexpr bool SUCCEEDED(HRESULT x) { return x>=0; }
inline constexpr bool FAILED(HRESULT x) { return x<0; }

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define JET2_INTEGER_PARTS(H) H HighPart; DWORD LowPart;
#else
#define JET2_INTEGER_PARTS(H) DWORD LowPart; H HighPart;
#endif
// QuadPart e le due metà devono esprimere lo stesso valore su host e su PPC.
union LARGE_INTEGER {
    struct { JET2_INTEGER_PARTS(LONG) };
    struct { JET2_INTEGER_PARTS(LONG) } u;
    LONGLONG QuadPart;
};
union ULARGE_INTEGER {
    struct { JET2_INTEGER_PARTS(DWORD) };
    struct { JET2_INTEGER_PARTS(DWORD) } u;
    ULONGLONG QuadPart;
};
#undef JET2_INTEGER_PARTS
struct RECT { LONG left, top, right, bottom; };
using LPRECT = RECT*;
struct POINT { LONG x,y; };
struct GUID { DWORD Data1; WORD Data2,Data3; BYTE Data4[8]; };
using IID = GUID;
using CLSID = GUID;
// Interfacce dichiarate coerentemente con le dichiarazioni originali Jet2.
// Gli oggetti vengono creati e distrutti dal medesimo ABI compilatore nativo;
// non usare queste vtable per chiamare oggetti binari MSVC dell'Xbox originale.
struct IUnknown {
    virtual HRESULT QueryInterface(const IID& id, void** object)=0;
    virtual ULONG AddRef()=0;
    virtual ULONG Release()=0;
};
struct IClassFactory : IUnknown {
    virtual HRESULT CreateInstance(IUnknown* outer, const IID& id, void** object)=0;
    virtual HRESULT LockServer(BOOL lock)=0;
};
extern "C" const IID IID_IUnknown;
extern "C" const IID IID_IClassFactory;
extern "C" const IID IID_AsyncIUnknown;
extern "C" const GUID GUID_NULL;
static_assert(sizeof(LARGE_INTEGER)==8 && sizeof(ULARGE_INTEGER)==8, "ABI interi 64-bit");
static_assert(sizeof(GUID)==16 && offsetof(GUID,Data4)==8 && sizeof(RECT)==16, "ABI GUID e RECT");
static_assert(sizeof(BOOL)==4 && sizeof(HRESULT)==4 && sizeof(WCHAR)==2, "ABI scalare");
#if defined(JET2_XBOX360_TARGET)
static_assert(sizeof(void*)==4 && sizeof(DWORD_PTR)==4 && __BYTE_ORDER__==__ORDER_BIG_ENDIAN__,
              "ABI PPC32 BE");
#endif

inline bool IsEqualGUID(const GUID& lhs, const GUID& rhs) noexcept {
    return lhs.Data1==rhs.Data1 && lhs.Data2==rhs.Data2 && lhs.Data3==rhs.Data3 &&
           std::memcmp(lhs.Data4,rhs.Data4,8)==0;
}
#define MAKEFOURCC(a,b,c,d) (DWORD(BYTE(a)) | DWORD(BYTE(b)) << 8 | DWORD(BYTE(c)) << 16 | DWORD(BYTE(d)) << 24)
#define FIELD_OFFSET(type,field) static_cast<LONG>(offsetof(type,field))

// Interfaccia del servizio memoria nativo host/xbox360/memory_abi.hpp.
// Restano simboli esterni: niente allocatore o Free fittizi.
extern "C" void* KernelVirtualAlloc(void*,std::size_t,std::uint32_t,std::uint32_t);
extern "C" int KernelVirtualFree(void*,std::size_t,std::uint32_t);
extern "C" BOOL VirtualProtect(void*,SIZE_T,DWORD,DWORD*);
#define VirtualAlloc KernelVirtualAlloc
#define VirtualFree KernelVirtualFree

// Dichiarazioni operative richieste dalla logica. Le implementazioni appartengono
// ai backend nativi; nessun valore di successo inventato.
extern "C" BOOL QueryPerformanceCounter(LARGE_INTEGER*);
extern "C" BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
extern "C" DWORD XGetVideoStandard();
extern "C" DWORD XGetVideoFlags();
inline constexpr DWORD XC_VIDEO_FLAGS_PAL_60Hz = 0x40;
inline constexpr int MAX_PATH = 260;

struct OVERLAPPED { ULONG_PTR Internal, InternalHigh; DWORD Offset, OffsetHigh; HANDLE hEvent; };
using LPOVERLAPPED_COMPLETION_ROUTINE = void (*)(DWORD,DWORD,OVERLAPPED*);
inline constexpr DWORD MEM_COMMIT=0x1000, MEM_RESERVE=0x2000, MEM_RELEASE=0x8000, PAGE_READWRITE=4;
#if defined(JET2_XBOX360_TARGET)
static_assert(sizeof(OVERLAPPED)==20 && offsetof(OVERLAPPED,hEvent)==16, "ABI OVERLAPPED PPC");
#endif
// Solo dichiarazioni: attesa del backend file/sistema.
extern "C" DWORD GetLastError();
extern "C" BOOL GetOverlappedResult(HANDLE,OVERLAPPED*,DWORD*,BOOL);
extern "C" BOOL ReadFileEx(HANDLE,void*,DWORD,OVERLAPPED*,LPOVERLAPPED_COMPLETION_ROUTINE);
extern "C" int wsprintfA(char*,const char*,...);
#define wsprintf wsprintfA

// Adattamento degli intrinsics MSVC agli atomici GCC, stessa semantica
// Interlocked* (operazione atomica e nuovo valore); non è un lock simulato.
template<class T> inline T _InterlockedIncrement(volatile T* value) noexcept {
#if defined(JET2_XBOX360_TARGET)
    static_assert(sizeof(T)==4, "Interlocked campo a 32 bit");
#endif
    return __sync_add_and_fetch(value, 1);
}
template<class T> inline T _InterlockedDecrement(volatile T* value) noexcept {
#if defined(JET2_XBOX360_TARGET)
    static_assert(sizeof(T)==4, "Interlocked campo a 32 bit");
#endif
    return __sync_sub_and_fetch(value, 1);
}

// Contratti Win32/Xbox già dichiarati dal port desktop, solo lato chiamante.
// Root e backend file/input forniranno i simboli operativi.
inline constexpr DWORD ERROR_SUCCESS=0, GENERIC_READ=0x80000000u, GENERIC_WRITE=0x40000000u;
inline constexpr DWORD FILE_SHARE_READ=1, FILE_SHARE_WRITE=2, CREATE_ALWAYS=2, OPEN_EXISTING=3, OPEN_ALWAYS=4;
inline constexpr DWORD FILE_ATTRIBUTE_NORMAL=0x80, FILE_FLAG_NO_BUFFERING=0x20000000u;
inline constexpr DWORD FILE_BEGIN=0, FILE_CURRENT=1, FILE_END=2;
#define INVALID_HANDLE_VALUE reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(-1))
extern "C" BOOL KernelReadFile(HANDLE,void*,DWORD,DWORD*,OVERLAPPED*);
extern "C" BOOL KernelWriteFile(HANDLE,const void*,DWORD,DWORD*,OVERLAPPED*);
#define ReadFile KernelReadFile
#define WriteFile KernelWriteFile
extern "C" BOOL CloseHandle(HANDLE);
extern "C" DWORD GetFileSize(HANDLE,DWORD*);
extern "C" DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);
extern "C" BOOL SetFilePointerEx(HANDLE,LARGE_INTEGER,LARGE_INTEGER*,DWORD);
extern "C" BOOL FlushFileBuffers(HANDLE);
extern "C" HANDLE CreateFileA(const char*,DWORD,DWORD,void*,DWORD,DWORD,HANDLE);
extern "C" BOOL DeleteFileA(const char*);
extern "C" BOOL CreateDirectoryA(const char*,void*);
#define CreateFile CreateFileA
#define DeleteFile DeleteFileA
#define CreateDirectory CreateDirectoryA
extern "C" void HostScreen(const char*,...);
struct XPP_DEVICE_TYPE { ULONG Reserved[3]; };
extern "C" XPP_DEVICE_TYPE XDEVICE_TYPE_GAMEPAD_TABLE, XDEVICE_TYPE_MEMORY_UNIT_TABLE;
extern "C" DWORD XGetDevices(XPP_DEVICE_TYPE*);
#define XDEVICE_TYPE_GAMEPAD (&XDEVICE_TYPE_GAMEPAD_TABLE)

extern "C" void Sleep(DWORD milliseconds);

// Contratti del servizio storage/salvataggi nativo (implementazione host/files.cpp).
extern "C" DWORD XCreateSaveGame(const char*,const WCHAR*,DWORD,DWORD,char*,UINT);
extern "C" DWORD XDeleteSaveGame(const char*,const WCHAR*);
extern "C" DWORD XMountMUA(DWORD,DWORD,char*);
extern "C" DWORD XUnmountMU(DWORD,DWORD);
struct XCALCSIG_SIGNATURE { BYTE Signature[20]; };
extern "C" HANDLE XCalculateSignatureBegin(DWORD);
extern "C" DWORD XCalculateSignatureUpdate(HANDLE,const BYTE*,ULONG);
extern "C" DWORD XCalculateSignatureEnd(HANDLE,XCALCSIG_SIGNATURE*);
extern "C" BOOL GetDiskFreeSpaceExA(const char*,ULARGE_INTEGER*,ULARGE_INTEGER*,ULARGE_INTEGER*);
#define GetDiskFreeSpaceEx GetDiskFreeSpaceExA
extern "C" DWORD XGetDiskSectorSizeA(const char*);
#define XGetDiskSectorSize XGetDiskSectorSizeA
extern "C" void OutputDebugStringA(const char*);
template<class T,class U> inline T InterlockedExchange(volatile T* value,U desired) noexcept {
#if defined(JET2_XBOX360_TARGET)
    static_assert(sizeof(T)==4, "Interlocked campo a 32 bit");
#endif
    return __atomic_exchange_n(value,static_cast<T>(desired),__ATOMIC_SEQ_CST);
}

// Thread e operazioni file: contratti degli adattatori nativi esistenti.
using LPTHREAD_START_ROUTINE = DWORD (*)(void*);
extern "C" HANDLE CreateThread(void*,DWORD,LPTHREAD_START_ROUTINE,void*,DWORD,DWORD*);
extern "C" [[noreturn]] void ExitThread(DWORD);
extern "C" DWORD ResumeThread(HANDLE);
extern "C" DWORD SuspendThread(HANDLE);
extern "C" BOOL SetThreadPriority(HANDLE,int);
extern "C" DWORD WaitForSingleObject(HANDLE,DWORD);
extern "C" BOOL SetFileAttributesA(const char*,DWORD);
extern "C" BOOL CopyFileA(const char*,const char*,BOOL);
#define SetFileAttributes SetFileAttributesA
#define CopyFile CopyFileA
struct LAUNCH_DATA { BYTE Data[3072]; };
struct LD_LAUNCH_DASHBOARD { DWORD dwReason,dwContext,dwParameter1,dwParameter2; BYTE Reserved[3072-16]; };
static_assert(sizeof(LAUNCH_DATA)==3072 && sizeof(LD_LAUNCH_DASHBOARD)==3072, "ABI dashboard");
extern "C" DWORD XLaunchNewImageA(const char*,LAUNCH_DATA*);
#define XLaunchNewImage XLaunchNewImageA

struct SYSTEMTIME { WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds; };
static_assert(sizeof(SYSTEMTIME)==16,"ABI SYSTEMTIME");
extern "C" void GetLocalTime(SYSTEMTIME*);

// Layout concordato con host/posix/windows.h, solo il primo slot è il lock.
struct CRITICAL_SECTION { void* lock; ULONG_PTR unused[3]; LONG LockCount,RecursionCount; HANDLE OwningThread; };
#if defined(JET2_XBOX360_TARGET)
static_assert(sizeof(CRITICAL_SECTION)==28 && offsetof(CRITICAL_SECTION,LockCount)==16,"ABI critical section PPC32");
#endif
extern "C" void InitializeCriticalSection(CRITICAL_SECTION*);
extern "C" void EnterCriticalSection(CRITICAL_SECTION*);
extern "C" void LeaveCriticalSection(CRITICAL_SECTION*);
extern "C" void DeleteCriticalSection(CRITICAL_SECTION*);
#define RtlInitializeCriticalSection InitializeCriticalSection
#define RtlEnterCriticalSection EnterCriticalSection
#define RtlLeaveCriticalSection LeaveCriticalSection
inline constexpr DWORD WAIT_OBJECT_0=0, WAIT_TIMEOUT=258, WAIT_FAILED=0xffffffffu, INFINITE=0xffffffffu;
inline constexpr DWORD WAIT_ABANDONED_0=0x80u, WAIT_IO_COMPLETION=0xc0u;
extern "C" DWORD WaitForMultipleObjects(DWORD,const HANDLE*,BOOL,DWORD);
extern "C" DWORD WaitForMultipleObjectsEx(DWORD,const HANDLE*,BOOL,DWORD,BOOL);
extern "C" DWORD WaitForSingleObjectEx(HANDLE,DWORD,BOOL);
extern "C" HANDLE CreateEventA(void*,BOOL,BOOL,const char*);
extern "C" BOOL SetEvent(HANDLE);
extern "C" BOOL ResetEvent(HANDLE);
extern "C" DWORD GetCurrentThreadId();
extern "C" DWORD SleepEx(DWORD,BOOL);
#define GetCurrentThread() reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(-2))

inline constexpr HRESULT CO_E_ALREADYINITIALIZED=static_cast<HRESULT>(0x800401f1u);
inline constexpr HRESULT HRESULT_FROM_WIN32(DWORD code) noexcept {
    return static_cast<HRESULT>(code)<=0 ? static_cast<HRESULT>(code) : static_cast<HRESULT>((code & 0xffffu) | 0x80070000u);
}
extern "C" HANDLE GetProcessHeap();
extern "C" void* RtlAllocateHeap(HANDLE,DWORD,SIZE_T);
#define HeapAlloc RtlAllocateHeap
extern "C" BOOL HeapFree(HANDLE,DWORD,void*);
extern "C" BOOL HeapDestroy(HANDLE);
extern "C" char* lstrcpyA(char*,const char*);
extern "C" char* lstrcatA(char*,const char*);
extern "C" int lstrlenA(const char*);
extern "C" int lstrcmpA(const char*,const char*);
extern "C" int lstrcmpiA(const char*,const char*);
extern "C" int GetThreadPriority(HANDLE);
extern "C" BOOL SetThreadPriorityBoost(HANDLE,BOOL);

inline constexpr UINT GPTR=0x40;
extern "C" HANDLE GlobalAlloc(UINT,SIZE_T);
extern "C" HANDLE LocalFree(HANDLE);
#define GlobalFree LocalFree
extern "C" BOOL SetRect(RECT*,int,int,int,int);
extern "C" BOOL CopyRect(RECT*,const RECT*);
extern "C" DWORD XGetAVPack();
extern "C" DWORD XGetAudioFlags();
extern "C" int wvsprintfA(char*,const char*,va_list);
extern "C" char* _gcvt(double,int,char*);

// ANSI FindFirstFile: identico contratto al provider host/posix/windows.h.
struct FILETIME { DWORD dwLowDateTime,dwHighDateTime; };
struct WIN32_FIND_DATAA { DWORD dwFileAttributes; FILETIME ftCreationTime,ftLastAccessTime,ftLastWriteTime;
    DWORD nFileSizeHigh,nFileSizeLow,dwReserved0,dwReserved1; CHAR cFileName[MAX_PATH]; CHAR cAlternateFileName[14]; };
using WIN32_FIND_DATA=WIN32_FIND_DATAA;
static_assert(sizeof(FILETIME)==8 && sizeof(WIN32_FIND_DATAA)==320 && offsetof(WIN32_FIND_DATAA,cFileName)==44,"ABI FindFirstFileA");
extern "C" HANDLE FindFirstFileA(const char*,WIN32_FIND_DATAA*);
extern "C" BOOL FindClose(HANDLE);
#define FindFirstFile FindFirstFileA

inline constexpr HRESULT CLASS_E_CLASSNOTAVAILABLE=static_cast<HRESULT>(0x80040111u);
inline constexpr HRESULT CLASS_E_NOAGGREGATION=static_cast<HRESULT>(0x80040110u);
