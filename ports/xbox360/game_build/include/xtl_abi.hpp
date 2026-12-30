#pragma once
// Tipi di scambio Xbox a 32 bit. Sono dichiarazioni, non emulazione delle API.
#include <cstddef>
#include <cstdint>
#include <cstring>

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
inline constexpr HRESULT E_INVALIDARG=static_cast<HRESULT>(0x80070057u);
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
