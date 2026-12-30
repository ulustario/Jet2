/* Mock solo per link host di adx_mwin/mw_lock con pthread reali. */
#pragma once
#include <pthread.h>
#include <stdint.h>
typedef unsigned int DWORD;
typedef int BOOL,LONG;
typedef void* HANDLE;
typedef pthread_mutex_t CRITICAL_SECTION;
typedef DWORD(*LPTHREAD_START_ROUTINE)(void*);
#define __stdcall
#define INFINITE 0xffffffffu
DWORD GetCurrentThreadId(void);
DWORD GetTickCount(void);
void InitializeCriticalSection(CRITICAL_SECTION*);
void EnterCriticalSection(CRITICAL_SECTION*);
void LeaveCriticalSection(CRITICAL_SECTION*);
HANDLE CreateEventA(void*,BOOL,BOOL,const char*);
BOOL CloseHandle(HANDLE);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE,DWORD);
HANDLE CreateThread(void*,DWORD,LPTHREAD_START_ROUTINE,void*,DWORD,DWORD*);
DWORD ResumeThread(HANDLE);
void ExitThread(DWORD) __attribute__((noreturn));
void Sleep(DWORD);
void D3DDevice_BlockUntilVerticalBlank(void);
