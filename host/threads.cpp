// Threads the game creates suspended. CRI's ADX suspends its threads at any time, but a new Windows thread first runs
// DLL attach code under the loader lock, and stopping there holds it for good. So these threads start first and then
// suspend themselves.
#include <windows.h>

#if !defined(JET2_XBOX360_TARGET)
namespace {

struct Start {
	LPTHREAD_START_ROUTINE routine;
	void * parameter;
	HANDLE started;
};

DWORD WINAPI Trampoline(void * data) {
	Start start = *(Start *)data;
	SetEvent(start.started);
	SuspendThread(GetCurrentThread());
	return start.routine(start.parameter);
}

}  // namespace
#endif

extern "C" HANDLE __stdcall HostCreateThread(SECURITY_ATTRIBUTES * security, SIZE_T stack, LPTHREAD_START_ROUTINE routine,
                                            void * parameter, DWORD flags, DWORD * id) {
#if defined(JET2_XBOX360_TARGET)
	// Nessun loader lock del DLL attach Windows: ThreadMain entra nel gate prima della routine.
	return CreateThread(security, stack, routine, parameter, flags, id);
#else
	if (!(flags & CREATE_SUSPENDED)) return CreateThread(security, stack, routine, parameter, flags, id);
	Start start = { routine, parameter, CreateEventA(nullptr, TRUE, FALSE, nullptr) };
	HANDLE thread = CreateThread(security, stack, Trampoline, &start, flags & ~CREATE_SUSPENDED, id);
	if (!thread) {
		CloseHandle(start.started);
		return nullptr;
	}
	WaitForSingleObject(start.started, INFINITE);
	CloseHandle(start.started);
	// past SetEvent it holds no lock. Wait until it has suspended itself, so the caller's ResumeThread starts it.
	for (;;) {
		DWORD count = SuspendThread(thread);
		ResumeThread(thread);
		if (count >= 1) break;
		Sleep(1);   // 0 could suspend it again before it gets there
	}
	return thread;
#endif
}

namespace {

// An APC in the thread's alertable wait, where it holds no lock
void CALLBACK Park(ULONG_PTR parked) {
	SetEvent((HANDLE)parked);
	SuspendThread(GetCurrentThread());
}

}  // namespace

// CAlertableThread::Suspend (x64/edits.py HOOKS). Stopped anywhere, the thread could be inside the heap and block
// everyone else, for good if the game never resumes it (CFileStream with flag 0x80). So it suspends itself at its
// next alertable wait, and this returns once it has.
extern "C" void __stdcall HostSuspendThread(HANDLE thread) {
#if defined(JET2_XBOX360_TARGET)
	// Non sospendere un thread esterno in un punto arbitrario. Solo una pausa cooperativa
	// sul suo prossimo wait alertable è permessa. Se già sospeso, incrementa il contatore.
	if (GetThreadId(thread) == GetCurrentThreadId()) { SuspendThread(thread); return; }
	if (SuspendThread(thread) != (DWORD)-1) return;
	HANDLE parked = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	if (!parked || !QueueUserAPC(Park, thread, (ULONG_PTR)parked)) {
		if (parked) CloseHandle(parked);
		OutputDebugStringA("Xbox 360: sospensione cooperativa APC non riuscita\n");
		return;
	}
	HANDLE handles[2] = { parked, thread };
	if (WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0) {
		// L'APC segnala l'evento prima di SuspendThread(self). Attendere l'effettivo contatore,
		// senza modificare il thread finché non è già sospeso. Termina anche se il thread finisce.
		for (;;) {
			DWORD c = SuspendThread(thread);
			if (c != (DWORD)-1) {
				ResumeThread(thread);
				if (c >= 1) break;
			} else if (WaitForSingleObject(thread, 0) != WAIT_TIMEOUT) break;
			Sleep(1);
		}
	}
	CloseHandle(parked);
#else
	DWORD count = SuspendThread(thread);
	if (count == (DWORD)-1) return;
	if (count > 0) return;   // parked already, needs one more resume
	ResumeThread(thread);
	if (GetThreadId(thread) == GetCurrentThreadId()) {
		SuspendThread(thread);
		return;
	}
	HANDLE parked = CreateEventA(nullptr, TRUE, FALSE, nullptr);
	if (!parked || !QueueUserAPC(Park, thread, (ULONG_PTR)parked)) {
		if (parked) CloseHandle(parked);
		SuspendThread(thread);
		return;
	}
	HANDLE handles[2] = { parked, thread };   // also returns if the thread ends
	if (WaitForMultipleObjects(2, handles, FALSE, INFINITE) == WAIT_OBJECT_0) {
		// past SetEvent it holds no lock. Wait until it has suspended itself.
		for (;;) {
			DWORD c = SuspendThread(thread);
			if (c == (DWORD)-1) break;
			ResumeThread(thread);
			if (c >= 1) break;
			Sleep(0);
		}
	}
	CloseHandle(parked);
#endif
}

