// CompileFlags: /O2 /Gy
/* CRI wxCi: file reads through the Xbox file API. Handles are 0x150-byte slots in a table of 40 at 0x273780. A
request reads nsct sectors of secsize bytes, overlapped or, with wxci_rdmode set, blocking. */
#include <xtl.h>
#include "cri.h"
#ifdef JET2_XBOX360_TARGET
#include "wxci_sector.h"
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#endif

typedef __int64 Sint64;

typedef struct {
	Uint8 used;
	Sint8 stat;
	Sint8 pad_0x02[2];
	void *buf;
	Sint32 unused_0x08;
	Sint32 secsize;
	Sint32 size;
	Sint32 nsect;
	Sint32 pos;
	Sint32 lastbytes;
	Sint32 nreq;
	char name[256];
	Sint32 incache;
	HANDLE hfile;
	OVERLAPPED ov;
	Sint32 off;
	Sint32 len;
	Sint32 started;
	Sint32 busy;
} WXCI;
#ifdef JET2_XBOX360_TARGET
_Static_assert(sizeof(WXCI) == 0x150, "CRI original wxci_obj stride");
#endif

extern WXCI wxci_obj[40];
extern char wxci_root_dir[256];
extern char wxci_err_str[256];
extern Sint64 wxci_ticksPerMs;
extern void (*wxci_err_func)();
extern void *wxci_err_obj;
extern Sint32 wxci_rdmode;
extern Sint32 (*wxci_get_fsize)(const char *fname);
extern HANDLE (*wxci_get_finfo)(const char *fname, Sint32 *size);
extern Sint32 wxci_svrflg;
extern void *wxci_vtbl[26];
extern void __stdcall wxci_trans_comp(DWORD status, DWORD nbytes, OVERLAPPED *ov);

extern Sint32 wxCrsForceUnlock(void);
extern void wxCrsRestoreLock(Sint32 level);
extern void wxCrsLock(void);
extern void wxCrsUnlock(void);
extern void HostLogLine(const char *line);   // host/log.cpp

extern void *memset(void *, int, unsigned int);
#pragma intrinsic(memset)
#ifdef JET2_XBOX360_TARGET
#define WXCI_FORMAT(out, ...) snprintf(out, sizeof(out), __VA_ARGS__)
#else
#define WXCI_FORMAT(out, ...) wsprintf(out, __VA_ARGS__)
#endif

static const char *const volatile wxci_build = "\nWXCI/XB Ver.1.15 Build:Dec 10 2001 17:51:36\n";

// Address: 0x00140110
void wxCiSetRootDir(char *s)
{
	if (s == 0) {
		wxci_root_dir[0] = 0;
		return;
	}
	#ifdef JET2_XBOX360_TARGET
	if (!jet2_wxci_path(wxci_root_dir, sizeof(wxci_root_dir), "", s)) {
		wxci_root_dir[0] = 0;
		return;
	}
#else
	lstrcpyA(wxci_root_dir, s);
#endif
}

// Address: 0x00140130
// Busy-waits for wxci_ticksPerMs, with the lock released
void wxci_wait(void)
{
	Sint32 level;
	Sint64 t0;
	Sint64 t1;
	level = wxCrsForceUnlock();
#ifdef JET2_XBOX360_TARGET
	// Non monopolizzare un core mentre il worker effettua I/O.
	Sleep(1);
	wxCrsRestoreLock(level);
	return;
#endif
	QueryPerformanceCounter((LARGE_INTEGER *)&t0);
	do {
		level += wxCrsForceUnlock();
		QueryPerformanceCounter((LARGE_INTEGER *)&t1);
	} while (t1 - t0 <= wxci_ticksPerMs);
	wxCrsRestoreLock(level);
}

// Address: 0x00140190
void wxci_call_errfn(void *code, const char *msg)
{
	if (wxci_err_func != 0)
		wxci_err_func(wxci_err_obj, msg, code);
}

// Address: 0x001401B0
// Overlapped read completion routine. The handle is passed in OVERLAPPED.hEvent.
void __stdcall wxci_trans_comp(DWORD status, DWORD nbytes, OVERLAPPED *ov)
{
	WXCI *h = (WXCI *)ov->hEvent;
	if (nbytes == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0109251:read error occurs.", 0);
		h->stat = 3;
	}
	h->busy = 0;
}

// Address: 0x001401F0
// Returns 1 while any open handle has stat 2 or a read in flight
Sint32 wxci_is_requested(void)
{
	WXCI *h;
	Sint32 i;
	for (i = 0; i < 40; i++) {
		h = &wxci_obj[i];
		if (
#ifdef JET2_XBOX360_TARGET
		    (h->used == 1 && h->stat == 2) || h->busy == 1
#else
		    h->used == 1 && (h->stat == 2 || h->busy == 1)
#endif
		    )
			return 1;
	}
	return 0;
}

// Address: 0x00140230
void wxCiEntryErrFunc(void (*func)(), void *obj)
{
	wxci_err_func = func;
	wxci_err_obj = obj;
}

// Address: 0x00140250
WXCI *wxci_alloc(void)
{
	WXCI *found = 0;
	Sint32 i;
#ifdef JET2_XBOX360_TARGET
	wxCrsLock();
#endif
	for (i = 0; i < 40; i++) {
		if (wxci_obj[i].used == 0) {
			found = &wxci_obj[i];
#ifdef JET2_XBOX360_TARGET
			found->used = 2; // slot riservato mentre Open rilascia il lock
#endif
			break;
		}
	}
#ifdef JET2_XBOX360_TARGET
	wxCrsUnlock();
#endif
	return found;
}

// Address: 0x00140290
void wxci_reset_hn(WXCI *h)
{
	#ifdef JET2_XBOX360_TARGET
	h->nsect = h->size / 0x800 + (h->size % 0x800 != 0);
#else
	h->nsect = (h->size + 0x7ff) / 0x800;
#endif
	h->secsize = 0x800;
	h->pos = 0;
	h->buf = 0;
	h->nreq = 0;
	h->lastbytes = 0;
	h->stat = 0;
#ifndef JET2_XBOX360_TARGET
	h->used = 1;
#endif
	h->started = 0;
	h->busy = 0;
	memset(&h->ov, 0, sizeof(OVERLAPPED));
	h->ov.hEvent = h;
#ifdef JET2_XBOX360_TARGET
	h->used = 1; // pubblica lo slot solo dopo completa inizializzazione
#endif
}

// Address: 0x001402F0
// Clamps the position to [0, nsect]
Sint32 wxCiSeek(WXCI *h, Sint32 off, Sint32 mode)
{
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092912:handl is null.", h);
		return 0;
	}
	wxCrsLock();
	#ifdef JET2_XBOX360_TARGET
	if (h->used != 1 || h->stat == 2 || h->busy) {
		Sint32 pos = h->pos; wxCrsUnlock(); return pos;
	}
#endif
	if (mode == 0)
		h->pos = off;
	else if (mode == 2)
		h->pos = h->nsect + off;
	else if (mode == 1)
		h->pos += off;
	h->pos = (h->pos < h->nsect) ? h->pos : h->nsect;
	h->pos = (h->pos <= 0) ? 0 : h->pos;
	wxCrsUnlock();
	return h->pos;
}

// Address: 0x00140380
Sint32 wxCiTell(WXCI *h)
{
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092912:handl is null.", 0);
		return 0;
	}
	return h->pos;
}

// Address: 0x001403B0
Sint32 wxCiReqRd(WXCI *h, Sint32 nsct, void *buf)
{
	Sint32 n;
	Sint32 c;
	Sint32 pos;
	Sint32 off;
	Sint32 bytes;
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092912:handl is null.", h);
		return 0;
	}
	if (nsct < 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092913:nsct < 0.(wxCiReqRd)", h);
		return 0;
	}
	if (buf == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092914:buf is null.(wxCiReqRd)", h);
		return 0;
	}
	if (nsct == 0) {
#ifdef JET2_XBOX360_TARGET
		wxCrsLock();
		if (h->used == 1 && h->stat != 2 && !h->busy) h->stat = 1;
		wxCrsUnlock();
#else
		h->stat = 1;
#endif
		return 0;
	}
	wxCrsLock();
	if (
#ifdef JET2_XBOX360_TARGET
	    h->used != 1 ||
#endif
	    wxci_is_requested() == 1) {
		wxCrsUnlock();
		return 0;
	}
	h->buf = buf;
	pos = h->pos;
	n = h->nsect - pos;
	h->lastbytes = 0;
	if (nsct < n)
		n = nsct;
	h->nreq = n;
	c = n;
	if (n >= 0x200)
		c = 0x200;
	#ifdef JET2_XBOX360_TARGET
	if (h->secsize <= 0 || pos < 0 || c < 0 ||
	    pos > INT_MAX / h->secsize || c > INT_MAX / h->secsize) {
		h->stat = 3;
		wxCrsUnlock();
		return 0;
	}
#endif
	off = h->secsize * pos;
	bytes = h->secsize * c;
	h->nreq = c;
	if (bytes == 0) {
		h->stat = 1;
		wxCrsUnlock();
		return 0;
	}
	h->off = off;
	h->len = bytes;
	h->stat = 2;
	h->started = 1;
	h->busy = 0;
	wxCrsUnlock();
	#ifndef JET2_XBOX360_TARGET
	if (wxci_rdmode == 0) {
		if (bytes % 0x800 != 0 || bytes < 0) {
			wxci_call_errfn(0, "E0109151:illegal read size.");
			return 0;
		}
		if (off % 0x800 != 0) {
			wxci_call_errfn(0, "E0109152:illegal seek position.");
			return 0;
		}
		if (((size_t)buf & 3) != 0) {
			wxci_call_errfn(0, "E0109153:illegal buffer alignment.");
			return 0;
		}
	}
#endif
	return h->nreq;
}

// Address: 0x00140540
void wxci_wait_trans_comp(WXCI *h)
{
	Sint32 i;
	for (i = 0; i < 25000; i++) {
		#ifdef JET2_XBOX360_TARGET
		Sint32 busy;
		wxCrsLock();
		busy = h->busy;
		wxCrsUnlock();
		if (!busy) return;
#else
		if (h->busy == 0)
			return;
		if (wxci_rdmode == 0)
			SleepEx(0, 1);
		else
			h->busy = 0;
#endif
		wxci_wait();
	}
	if (wxci_err_func != 0)
		wxci_err_func(wxci_err_obj, "E0109232:Timeout. (Waiting for transmission)", 0);
}

// Address: 0x001405B0
Sint32 wxCiGetStat(WXCI *h)
{
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092912:handl is null.", 0);
		return 0;
	}
	return h->stat;
}

// Address: 0x001405E0
Sint32 wxCiGetSctLen(WXCI *h)
{
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0040301:handl is null.", 0);
		return 0;
	}
	return h->secsize;
}

// Address: 0x00140610
void wxCiSetSctLen(WXCI *h, Sint32 size)
{
	Sint32 old;
	Sint32 bytes;
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0040302:handl is null.", h);
		return;
	}
	#ifdef JET2_XBOX360_TARGET
	if (size <= 0 || size % 32 != 0 || h->stat == 2 ||
	    h->secsize <= 0 || h->pos < 0 || h->pos > INT_MAX / h->secsize) {
#else
	if (h->secsize % 32 != 0) {
#endif
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0040303:invalidate size.", 0);
		return;
	}
	old = h->secsize;
	bytes = h->pos * old;
	h->secsize = size;
	#ifdef JET2_XBOX360_TARGET
	h->nsect = h->size / size + (h->size % size != 0);
#else
	h->nsect = (h->size + size - 1) / size;
#endif
	h->pos = bytes / size;
	#ifdef JET2_XBOX360_TARGET
	h->lastbytes = h->nreq >= 0 && h->nreq <= INT_MAX / size ? h->nreq * size : 0;
#else
	h->lastbytes = h->nreq * size;
#endif
}

// Address: 0x001406A0
Sint32 wxCiGetNumTr(WXCI *h)
{
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092912:handl is null.", 0);
		return 0;
	}
	return h->lastbytes;
}

// Address: 0x001406D0
HANDLE wxci_open_without_cache(const char *fname)
{
	Sint32 level;
	HANDLE hf;
	level = wxCrsForceUnlock();
	#ifdef JET2_XBOX360_TARGET
	// Il server CRI possiede il worker; il kernel target non ha I/O asincrono nativo.
	hf = CreateFile(fname, 0x80000000, 1, 0, 3, 0x10000000, 0);
#else
	if (wxci_rdmode == 0)
		hf = CreateFile(fname, 0x80000000, 1, 0, 3, 0x70000000, 0);
	else
		hf = CreateFile(fname, 0x80000000, 1, 0, 3, 0x10000000, 0);
#endif
	if (hf == (HANDLE)-1) {
		// the original left the lock released here
		wxCrsRestoreLock(level);
		WXCI_FORMAT(wxci_err_str, "E0092911:can not open '%s'.(wxCiOpen)", fname);
		HostLogLine(wxci_err_str);
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, wxci_err_str, 0);
		return 0;
	}
	wxCrsRestoreLock(level);
	return hf;
}

// Address: 0x00140760
Uint32 wxci_get_fsize_without_cache(const char *fname)
{
	Sint32 level;
	HANDLE hf;
	#ifndef JET2_XBOX360_TARGET
	WIN32_FIND_DATA fd;
#endif
	Uint32 size;
	#ifdef JET2_XBOX360_TARGET
	DWORD high = 0;
	hf = wxci_open_without_cache(fname);
	if (!hf) return 0;
	level = wxCrsForceUnlock();
	size = GetFileSize(hf, &high);
	CloseHandle(hf);
	wxCrsRestoreLock(level);
	return high || size > INT_MAX ? 0 : size;
#else
	level = wxCrsForceUnlock();
	hf = FindFirstFile(fname, &fd);
	if (hf == (HANDLE)-1) {
		// same here
		wxCrsRestoreLock(level);
		WXCI_FORMAT(wxci_err_str, "E0040201:can not open '%s'.(wxCiGetFileSize)", fname);
		HostLogLine(wxci_err_str);
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, wxci_err_str, 0);
		return 0;
	}
	CloseHandle(hf);
	size = fd.nFileSizeLow;
	wxCrsRestoreLock(level);
	return size;
#endif
}

// Address: 0x001407E0
Sint32 wxci_start_trans(WXCI *h)
{
	Sint32 r;
	DWORD nread;
#ifdef JET2_XBOX360_TARGET
	Sint32 level;
#endif
	wxCrsLock();
#ifdef JET2_XBOX360_TARGET
	if (h->used != 1 || h->stat != 2 || !h->started || h->busy) {
		wxCrsUnlock();
		return 0;
	}
#endif
	h->started = 0;
	h->busy = 1;
	wxCrsUnlock();
	#ifdef JET2_XBOX360_TARGET
	// Nessun OVERLAPPED pendente: la lettura avviene nel worker CRI.
	// EOF parziale valido viene riempito a zero, errore/troncamento imprevisto no.
	level = wxCrsForceUnlock();
	nread = 0;
	r = SetFilePointer(h->hfile, h->off, 0, 0) == (DWORD)h->off &&
	    ReadFile(h->hfile, h->buf, h->len, &nread, 0) &&
	    jet2_wxci_complete(h->buf, h->size, h->off, h->len, nread);
	wxCrsRestoreLock(level);
	wxCrsLock();
	h->lastbytes = r ? h->len : 0;
	if (r) h->pos += h->nreq;
	h->stat = r ? 1 : 3;
	h->busy = 0;
	if (!r) wxci_call_errfn(h, "E0111262:read error occurs.");
	wxCrsUnlock();
	return r;
#else
	if (wxci_rdmode == 0) {
		h->ov.Offset = h->off;
		r = ReadFileEx(h->hfile, h->buf, h->len, &h->ov, wxci_trans_comp);
	} else {
		SetFilePointer(h->hfile, h->off, 0, 0);
		r = ReadFile(h->hfile, h->buf, h->len, &nread, 0);
		if (r == 0 && wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0111262:read error occurs.", r);
	}
	if (r == 0) {
		wxCrsLock();
		h->started = 1;
		h->busy = 0;
		wxCrsUnlock();
	}
	return r;
#endif
}

// Address: 0x001408C0
Sint32 wxci_get_fsize_from_fpath(const char *fname)
{
	Sint32 r;
	if (wxci_get_fsize != 0) {
		r = wxci_get_fsize(fname);
		if (r >= 0)
			return r;
#ifndef JET2_XBOX360_TARGET
		WXCI_FORMAT(wxci_err_str, "E0109261:'%s' is not in cache.(wxCiGetFileSize)", fname);
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, wxci_err_str, 0);
#endif
	}
	return wxci_get_fsize_without_cache(fname);
}

// Address: 0x00140920
Sint32 wxCiGetFileSize(const char *fname)
{
	char path[256];
	if (fname == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092901:fname is null.(wxCiGetFileSize)", fname);
		return 0;
	}
	#ifdef JET2_XBOX360_TARGET
	if (!jet2_wxci_path(path, sizeof(path), wxci_root_dir, fname)) return 0;
#else
	lstrcpyA(path, wxci_root_dir);
	lstrcatA(path, fname);
#endif
	return wxci_get_fsize_from_fpath(path);
}

// Address: 0x00140990
WXCI *wxCiOpen(const char *fname, Sint32 unused, Sint32 rw)
{
	char path[256];
	Sint32 size;
	WXCI *h;
	HANDLE hf;
	if (fname == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092908:fname is null.(wxCiOpen)", fname);
		return 0;
	}
	if (rw != 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092909:rw is illigal.(wxCiOpen)", 0);
		return 0;
	}
	h = wxci_alloc();
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092910:not enough handle resource.(wxCiOpen)", h);
		return 0;
	}
	#ifdef JET2_XBOX360_TARGET
	if (!jet2_wxci_path(path, sizeof(path), wxci_root_dir, fname)) {
		wxCrsLock(); memset(h, 0, sizeof(WXCI)); wxCrsUnlock();
		return 0;
	}
#else
	lstrcpyA(path, wxci_root_dir);
	lstrcatA(path, fname);
#endif
	lstrcpyA(h->name, path);
	if (wxci_get_finfo != 0) {
		hf = wxci_get_finfo(path, &size);
		if (hf == 0) {
#ifndef JET2_XBOX360_TARGET
			WXCI_FORMAT(wxci_err_str, "E0109141:'%s' is not in cache.(wxCiOpen)", path);
			wxci_call_errfn(hf, wxci_err_str);
#endif
		} else {
			h->incache = 1;
			goto opened;
		}
	}
	hf = wxci_open_without_cache(path);
	#ifdef JET2_XBOX360_TARGET
	{
		DWORD high = 0, low = hf ? GetFileSize(hf, &high) : (DWORD)-1;
		size = high || low > INT_MAX ? -1 : (Sint32)low;
	}
#else
	size = wxci_get_fsize_from_fpath(h->name);
#endif
	if (hf == 0) {
#ifdef JET2_XBOX360_TARGET
		wxCrsLock(); memset(h, 0, sizeof(WXCI)); wxCrsUnlock();
#else
		memset(h, 0, sizeof(WXCI));
#endif
		return 0;
	}
opened:
	#ifdef JET2_XBOX360_TARGET
	if (size < 0) {
		if (!h->incache) CloseHandle(hf);
		wxCrsLock(); memset(h, 0, sizeof(WXCI)); wxCrsUnlock();
		return 0;
	}
#endif
	#ifdef JET2_XBOX360_TARGET
	wxCrsLock();
#endif
	h->hfile = hf;
	h->size = size;
	wxci_reset_hn(h);
#ifdef JET2_XBOX360_TARGET
	wxCrsUnlock();
#endif
	return h;
}

// Address: 0x00140AF0
void wxCiStopTr(WXCI *h)
{
	if (h == 0) {
		if (wxci_err_func != 0)
			wxci_err_func(wxci_err_obj, "E0092912:handl is null.", h);
		return;
	}
	#ifdef JET2_XBOX360_TARGET
	wxCrsLock();
	if (h->stat == 0 && !h->busy) { wxCrsUnlock(); return; }
	wxCrsUnlock();
#else
	if (h->stat == 0)
		return;
#endif
	#ifdef JET2_XBOX360_TARGET
	// Impedisce l'avvio tardivo di una richiesta annullata; un worker gia'
	// partito resta proprietario di buffer/handle fino al completamento.
	wxCrsLock();
	h->started = 0;
	wxCrsUnlock();
#endif
	if (h->stat == 2)
		wxci_wait_trans_comp(h);
	wxCrsLock();
#ifdef JET2_XBOX360_TARGET
	if (h->busy) {
		wxCrsUnlock();
		HostLogLine("WXCI: cannot close while native read is in flight");
		abort();
	}
#endif
	h->started = 0;
	h->busy = 0;
	h->stat = 0;
	wxCrsUnlock();
}

// Address: 0x00140B50
void *wxCiGetInterface(void)
{
	(void)wxci_build;
	memset(wxci_root_dir, 0, sizeof(wxci_root_dir));
	QueryPerformanceFrequency((LARGE_INTEGER *)&wxci_ticksPerMs);
	wxci_ticksPerMs = wxci_ticksPerMs / 1000;
	return wxci_vtbl;
}

// Address: 0x00140BA0
void wxCiExecHndl(WXCI *h)
{
	wxCrsLock();
	if (wxci_svrflg != 0) {
		wxCrsUnlock();
		return;
	}
	wxci_svrflg = 1;
	wxCrsUnlock();
	if (h->stat == 2) {
		if (h->started == 1)
			wxci_start_trans(h);
		#ifndef JET2_XBOX360_TARGET
		if (h->busy == 1) {
			if (wxci_rdmode == 0)
				SleepEx(0, 1);
			else
				h->busy = 0;
			if (h->busy == 0) {
				h->lastbytes = h->secsize * h->nreq;
				h->pos += h->nreq;
				h->stat = 1;
			}
		}
#endif
	}
#ifdef JET2_XBOX360_TARGET
	wxCrsLock();
	wxci_svrflg = 0;
	wxCrsUnlock();
#else
	wxci_svrflg = 0;
#endif
}

// Address: 0x00140C30
void wxCiExecServer(void)
{
	Sint32 i;
	for (i = 0; i < 40; i++) {
		if (
#ifdef JET2_XBOX360_TARGET
		    wxci_obj[i].used == 1
#else
		    wxci_obj[i].used != 0
#endif
		    )
			wxCiExecHndl(&wxci_obj[i]);
	}
}

// Address: 0x00140C60
void wxCiClose(WXCI *h)
{
	HANDLE hf;
	Sint32 level;
	if (h == 0)
		return;
#ifdef JET2_XBOX360_TARGET
	wxCrsLock();
	if (h->used != 1) { wxCrsUnlock(); return; }
	h->used = 2; // chiusura: niente nuove richieste
	wxCrsUnlock();
#endif
	wxCiStopTr(h);
	if (h->incache == 0) {
		hf = h->hfile;
		if (hf != 0) {
			level = wxCrsForceUnlock();
			CloseHandle(hf);
			wxCrsRestoreLock(level);
		}
	}
	#ifdef JET2_XBOX360_TARGET
	wxCrsLock();
	memset(h, 0, sizeof(WXCI));
	wxCrsUnlock();
#else
	if (h->used == 1) {
		h->used = 0;
		memset(h, 0, sizeof(WXCI));
	}
#endif
}











extern unsigned char wxci_tmp[0x40];




// Address: 0x0022DB98
void *wxci_vtbl[26] = {
	(void *)wxCiExecServer, (void *)wxCiEntryErrFunc, (void *)wxCiGetFileSize, 0,
	(void *)wxCiOpen, (void *)wxCiClose, (void *)wxCiSeek, (void *)wxCiTell,
	(void *)wxCiReqRd, 0, (void *)wxCiStopTr, (void *)wxCiGetStat,
	(void *)wxCiGetSctLen, (void *)wxCiSetSctLen, (void *)wxCiGetNumTr, 0,
	0, 0, 0, 0,
	0, 0, 0, 0,
	0, 0
};

// Address: 0x002615C0
Sint32 wxci_rdmode = 0;

// Address: 0x002615C4
void (*wxci_err_func)() = {0};

// Address: 0x002615C8
void * wxci_err_obj = 0;

// Address: 0x002615CC
HANDLE (*wxci_get_hndl)(const char *fname) = {0};

// Address: 0x002615D0
Sint32 (*wxci_get_fsize)(const char *fname) = {0};

// Address: 0x002615D4
HANDLE (*wxci_get_finfo)(const char *fname, Sint32 *size) = {0};

// Address: 0x002615D8
Sint32 wxci_svrflg = 0;
