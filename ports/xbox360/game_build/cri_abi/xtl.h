#pragma once
// ABI C del middleware (nessun header SDK C++ e nessun thunk simulato).
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#define WINAPI
#define CALLBACK
#define __stdcall
#define __cdecl
#define __fastcall
#define __int64 long long
#define __declspec(x) JET2_CRI_DECLSPEC_##x
#define JET2_CRI_DECLSPEC_selectany __attribute__((weak))
#define JET2_CRI_DECLSPEC_noinline __attribute__((noinline))
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD, UINT, ULONG;
typedef int32_t BOOL, LONG, HRESULT;
typedef uintptr_t ULONG_PTR, SIZE_T;
typedef void *HANDLE;
typedef struct HWND__ *HWND;
typedef struct { DWORD Data1; WORD Data2,Data3; BYTE Data4[8]; } GUID;
typedef struct IUnknown IUnknown;
typedef struct { float x,y,z; } D3DVECTOR;
typedef union { int64_t QuadPart; } LARGE_INTEGER;
typedef struct { ULONG_PTR Internal,InternalHigh; DWORD Offset,OffsetHigh; HANDLE hEvent; } OVERLAPPED;
typedef struct { DWORD nLength; void *lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct { void *lock; ULONG_PTR unused[3]; LONG LockCount,RecursionCount; HANDLE OwningThread; } CRITICAL_SECTION;
typedef DWORD (*LPTHREAD_START_ROUTINE)(void *);
typedef void (*LPOVERLAPPED_COMPLETION_ROUTINE)(DWORD,DWORD,OVERLAPPED*);
#define TRUE 1
#define FALSE 0
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define WAIT_FAILED ((DWORD)-1)
#define INFINITE ((DWORD)-1)
#define CREATE_SUSPENDED 4
#include "jet2_legacy/xtl_dsound.h"
HANDLE HostCreateFile(const char*,DWORD,DWORD,SECURITY_ATTRIBUTES*,DWORD,DWORD,HANDLE);
HANDLE KernelCreateThread(SECURITY_ATTRIBUTES*,SIZE_T,LPTHREAD_START_ROUTINE,void*,DWORD,DWORD*);
BOOL KernelReadFile(HANDLE,void*,DWORD,DWORD*,OVERLAPPED*);
BOOL ReadFileEx(HANDLE,void*,DWORD,OVERLAPPED*,LPOVERLAPPED_COMPLETION_ROUTINE);
BOOL CloseHandle(HANDLE);
DWORD GetFileSize(HANDLE,DWORD*);
DWORD SetFilePointer(HANDLE,LONG,LONG*,DWORD);
HANDLE GetCurrentThread(void);
DWORD GetCurrentThreadId(void);
DWORD GetTickCount(void);
DWORD SuspendThread(HANDLE);
DWORD ResumeThread(HANDLE);
BOOL SetThreadPriority(HANDLE,int);
int GetThreadPriority(HANDLE);
BOOL SetThreadPriorityBoost(HANDLE,BOOL);
void ExitThread(DWORD) __attribute__((noreturn));
void D3DDevice_BlockUntilVerticalBlank(void);
void Sleep(DWORD);
DWORD SleepEx(DWORD,BOOL);
HANDLE CreateEventA(SECURITY_ATTRIBUTES*,BOOL,BOOL,const char*);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE,DWORD);
void InitializeCriticalSection(CRITICAL_SECTION*);
void EnterCriticalSection(CRITICAL_SECTION*);
void LeaveCriticalSection(CRITICAL_SECTION*);
void DeleteCriticalSection(CRITICAL_SECTION*);
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
int lstrlenA(const char*);
int lstrcmpiA(const char*,const char*);
char *lstrcpyA(char*,const char*);
char *lstrcatA(char*,const char*);
int wsprintfA(char*,const char*,...);
BOOL HeapDestroy(HANDLE);
BOOL KernelHeapFree(HANDLE,DWORD,void*);
static inline LONG InterlockedExchange(LONG volatile *p,LONG v) { return __atomic_exchange_n(p,v,__ATOMIC_SEQ_CST); }
static inline LONG InterlockedIncrement(LONG volatile *p) { return __sync_add_and_fetch(p,1); }
static inline LONG InterlockedDecrement(LONG volatile *p) { return __sync_sub_and_fetch(p,1); }
#define CreateFile HostCreateFile
#define CreateThread KernelCreateThread
#define ReadFile KernelReadFile
#define CreateEvent CreateEventA
#define HeapFree KernelHeapFree
#define wsprintf wsprintfA
#ifdef JET2_XBOX360_TARGET
_Static_assert(sizeof(void*)==4 && sizeof(OVERLAPPED)==20,"CRI PPC32");
_Static_assert(sizeof(CRITICAL_SECTION)==28 && sizeof(LARGE_INTEGER)==8,"CRI kernel");
_Static_assert(sizeof(WAVEFORMATEX)==18 && sizeof(DSBUFFERDESC)==24,"CRI DSound");
#endif
