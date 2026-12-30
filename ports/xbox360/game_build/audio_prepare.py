#!/usr/bin/env python3
"""Materializza solo le TU CRI native dalla preparazione del gioco."""
import argparse
from pathlib import Path
import re

def replace(s, old, new, n=1):
    if s.count(old) != n:
        raise ValueError(f"CRI native: expected {n} of {old!r}, found {s.count(old)}")
    return s.replace(old,new)

def transform(name, s):
    if name == "adx_dcd.c":
        s=replace(s,"*(Uint16 *)(buf + i) == 0x80","CRI_BE16(buf + i) == 0x8000")
        # Conserva i vecchi scambi su valore LE esplicito, non su parola CPU.
        s,n=re.subn(r"\*\(Uint16 \*\)\((buf \+ [0-9a-fx]+)\)",r"CRI_LE16(\1)",s)
        if n!=7: raise ValueError(f"ADX header swaps: {n} vs 7")
        s,n=re.subn(r"SWAP32\(\*\(Sint32 \*\)\((buf \+ 0x[0-9a-f]+)\)\)",r"(Sint32)CRI_BE32(\1)",s)
        if n!=4: raise ValueError("ADX loop words")
        s=replace(s,"(CRI_BE16S(buf + 8) << 16) | (buf[10] << 8) | buf[11]","CRI_BE32(buf + 8)")
    elif name == "adx_adpcm.c":
        s=replace(s,'#include "cri_ext.h"','#include "cri_ext.h"\n#include "cri_be.h"')
        s=replace(s,"SWAP16(*(Uint16 *)p)","CRI_BE16(p)",3)
        s=replace(s,"SWAP16(*(Uint16 *)(p + 0x12))","CRI_BE16(p + 0x12)",2)
    elif name == "adx_sjd.c":
        s=replace(s,'#define GET16(p) ((Uint16)((*(Uint16 *)(p) << 8) | (*(Uint16 *)(p) >> 8)))','#include "cri_be.h"\n#define GET16(p) CRI_BE16((const Uint8 *)(p))')
    # Coerenza tra dichiarazioni di gioco e definizioni ricostruite.
    if name == "adx_sjd.c":
        s=replace(s,"void ADXSJD_Destroy(ADX_SJD *sjd)\n{","void ADXSJD_Destroy(ADXSJD handle)\n{\n\tADX_SJD *sjd=(ADX_SJD*)handle;")
        s=replace(s,"extern ADX_SJD adxsjd_obj[16];","_Static_assert(sizeof(ADX_SJD)==156,\"CRI SJD stride\");\nextern ADX_SJD adxsjd_obj[16];")
    if name == "adx_stmc.c":
        s=replace(s,"void ADXSTM_Close(ADX_STM *stm)\n{","void ADXSTM_Close(ADXSTM handle)\n{\n\tADX_STM *stm=(ADX_STM*)handle;")
    if name == "lsc.c":
        s=replace(s,"void LSC_Destroy(LSC *lsc)\n{","void LSC_Destroy(void *handle)\n{\n\tLSC *lsc=(LSC*)handle;")
        s=replace(s,"extern void LSC_EntryErrFunc(void *func, void *obj);","/* prototipo condiviso in cri_ext.h */")
    if name == "adx_tsvr.c":
        s=replace(s,"ADXRNA_GetNumRoom(rna)","ADXRNA_GetNumRoom()")
        s=replace(s,"extern Sint32 ADXRNA_GetNumRoom(ADXRNA rna);","extern Sint32 ADXRNA_GetNumRoom(void);")
    if name == "adx_xb.c":
        s=replace(s,"mwRnaSetupSnd(0, ds);","mwRnaSetupSnd(0, (void*)(uintptr_t)(Uint32)ds);")
        s=replace(s,"(void (*)(void *))ADXXB_ExecServerEx","ADXXB_ExecServerEx")
        s=replace(s,"extern ADX_TALK adxt_obj[16];","_Static_assert(sizeof(ADX_TALK)==168,\"CRI ADX talk stride\");\nextern ADX_TALK adxt_obj[16];")
    if name == "adx_tlk2.c":
        s=replace(s,"wxCiSetRootDir(*sprmd);","wxCiSetRootDir((char*)(uintptr_t)(Uint32)*sprmd);")
    if name == "cri_cvfs.c":
        # Il callback restituisce un puntatore alla tabella di device.
        # Mantieni le funzioni WXCI/MFCI void* senza cast funzionale incompatibile.
        s=replace(s,"CVFS_DEVIF *(*func)(void)","void *(*func)(void)",2)
    if name == "mw_rna.c":
        s=replace(s,"extern MWRNA mwg_rna_obj[16];","_Static_assert(sizeof(MWRNA)==164,\"CRI RNA stride\");\nextern MWRNA mwg_rna_obj[16];")
    if name == "mw_snd.c":
        s=replace(s,"extern MWSND mwg_ds_obj[16];","_Static_assert(sizeof(MWSND)==48,\"CRI DS buffer stride\");\nextern MWSND mwg_ds_obj[16];")
    if name == "lsc_ini.c":
        s=replace(s,"extern LSC lsc_obj[16];","_Static_assert(sizeof(LSC)==1080,\"CRI LSC stride\");\nextern LSC lsc_obj[16];")
    # Il simbolo NoOp originale è documentato corpo vuoto in docs/open.md.
    # Non creare stub linker: elimina la chiamata senza effetti nei tre caller.
    if name in ("mw_rna.c","adx_fs.c","adx_tsvr.c"):
        s=re.sub(r"^extern void NoOp\([^\n]*\);\n","",s,flags=re.M)
        s=re.sub(r"\bNoOp\([^\n]*\);","(void)0; /* corpo vuoto originale */",s)
    # CVFS riceve il vero puntatore buffer e inoltra il messaggio WXCI/MFCI
    # (l'originale ricostruito chiamava il callback utente col solo contesto).
    if name == "cri_cvfs.c":
        s=replace(s,"void (*entryerr)(void (*func)(void *), void *obj);","void (*entryerr)(void (*func)(void *, const char *, const void *), void *obj);")
        s=replace(s,"Sint32 (*reqrd)(void *obj, Sint32 a, Sint32 b);","Sint32 (*reqrd)(void *obj, Sint32 a, void *b);")
        s=replace(s,"Sint32 cvFsReqRd(CVFS_HANDLE *h, Sint32 a, Sint32 b)","Sint32 cvFsReqRd(CVFS_HANDLE *h, Sint32 a, void *b)")
        s=replace(s,"void cvFsCallUsrErrFn(void *p)\n{\n\tif (cvfs_errfn != 0)\n\t\tcvfs_errfn(cvfs_errobj);\n}","void cvFsCallUsrErrFn(void *p, const char *msg, const void *code)\n{\n\t(void)p; (void)code;\n\tif (cvfs_errfn != 0) cvfs_errfn(cvfs_errobj, msg);\n}")
        s=replace(s,"cvfs_errfn(cvfs_errobj, msg, 0);","cvfs_errfn(cvfs_errobj, msg);")
        s=replace(s,"extern void (*cvfs_errfn)();","extern void (*cvfs_errfn)(void *, const char *);")
        s=replace(s,"void (*cvfs_errfn)() = 0;","void (*cvfs_errfn)(void *, const char *) = 0;")
        s=replace(s,"void cvFsEntryErrFunc(void (*func)(), void *obj)","void cvFsEntryErrFunc(void (*func)(void *, const char *), void *obj)")
        s=replace(s,"void cvFsFinish(void)\n{\n\tCVFS_HANDLE *h;","void cvFsInit(void) { if (cvfs_init_cnt < INT_MAX) ++cvfs_init_cnt; }\n\nvoid cvFsFinish(void)\n{\n\tif (cvfs_init_cnt <= 0) return;\n\tCVFS_HANDLE *h;")
        s=replace(s,'for (i = 0; i < 32; i++)\n\t\t\tcvfs_tbl[i].name[0] = 0;','for (i = 0; i < 32; i++) {\n\t\t\tcvfs_tbl[i].name[0] = 0;\n\t\t\tcvfs_tbl[i].dev = 0;\n\t\t}\n\t\tcvfs_errfn = 0; cvfs_errobj = 0;')
        s='#include <limits.h>\n'+s
    if name == "adx_tlk2.c":
        s=replace(s,"void adxxb_err_dvd(void *obj, Char8 *msg)","void adxxb_err_dvd(void *obj, const char *msg)")
        s=replace(s,"cvFsEntryErrFunc(adxxb_err_dvd, 0);","cvFsInit();\n\tcvFsEntryErrFunc(adxxb_err_dvd, 0);")
        s=replace(s,"ADXFIC_Finish();\n\tcvFsFinish();","cvFsFinish();\n\tADXFIC_Finish();")
    if name == "adx_errs.c":
        s='#include <stdio.h>\n'+s
        s=replace(s,"extern void SVM_CallErr(const char *msg);","extern void SVM_CallErr(const char *msg, ...);")
        s=replace(s,"strncpy(adxerr_msg, msg, 0xff);","snprintf(adxerr_msg, sizeof(adxerr_msg), \"%s\", msg);",2)
        s=replace(s,"strncat(adxerr_msg, path, 0xff);","if (path) strncat(adxerr_msg, path, sizeof(adxerr_msg) - strlen(adxerr_msg) - 1);")
        s=replace(s,"SVM_CallErr(adxerr_msg);","SVM_CallErr(\"%s\", adxerr_msg);",2)
    if name == "svm.c":
        s='#include <stdio.h>\n'+s
        s=replace(s,"vsprintf(svmerr_msg, fmt, args);","vsnprintf(svmerr_msg, sizeof(svmerr_msg), fmt, args);")
        s=replace(s,"strncpy(svmerr_msg, msg, 255);","snprintf(svmerr_msg, sizeof(svmerr_msg), \"%s\", msg);")
    # La ricostruzione x86 usava forwarder C senza parametri per ottenere
    # jump che lasciavano gli argomenti sullo stack. In C/PPC quei wrapper
    # perdono argomenti e ritorni: usare le firme reali di mw_rna.c.
    if name == "adx_rnas.c":
        s=replace(s,"extern void mwRnaCreate();","struct MWRNA;\nextern struct MWRNA *mwRnaCreate(SJ *, Sint32);")
        for func in ("Stop","SetTransSw","SetPlaySw","GetTime","GetNumData","SetNumChan","SetSfreq","SetOutVol","SetOutPan","SetBitPerSmpl"):
            signatures={"Stop":("void","struct MWRNA *"),"GetNumData":("Sint32","struct MWRNA *"),
                        "GetTime":("void","struct MWRNA *, Sint32 *, Sint32 *"),
                        "SetOutPan":("void","struct MWRNA *, Sint32, Sint32")}
            ret, args=signatures.get(func,("void","struct MWRNA *, Sint32"))
            s=replace(s,f"extern void mwRna{func}();",f"extern {ret} mwRna{func}({args});")
        s=replace(s,"extern void mwRnaDestroy(ADXRNA rna);","extern void mwRnaDestroy(struct MWRNA *rna);")
        s=replace(s,"extern void mwRnaSetStmHdInfo(ADXRNA rna, Sint32 b, Sint32 *out);","extern void mwRnaSetStmHdInfo(struct MWRNA *rna, Sint32 b, Sint32 *out);")
        s=replace(s,"void ADXRNA_Create()\n{\n\tmwRnaCreate();\n}","ADXRNA ADXRNA_Create(SJ *sj, Sint32 maxnch)\n{\n\treturn mwRnaCreate(sj,maxnch);\n}")
        s=replace(s,"mwRnaStop(rna);\n\tmwRnaDestroy(rna);","mwRnaStop((struct MWRNA*)rna);\n\tmwRnaDestroy((struct MWRNA*)rna);")
        for func,args,call in (("Stop","",""),("SetTransSw",", Sint32 v",",v"),("SetPlaySw",", Sint32 v",",v"),
                 ("GetTime",", Sint32 *a, Sint32 *b",",a,b"),("SetNumChan",", Sint32 v",",v"),
                 ("SetSfreq",", Sint32 v",",v"),("SetOutVol",", Sint32 v",",v"),
                 ("SetOutPan",", Sint32 ch, Sint32 pan",",ch,pan"),("SetBitPerSmpl",", Sint32 v",",v")):
            s=replace(s,f"void ADXRNA_{func}()\n{{\n\tmwRna{func}();\n}}",f"void ADXRNA_{func}(ADXRNA rna{args})\n{{\n\tmwRna{func}((struct MWRNA*)rna{call});\n}}")
        s=replace(s,"void ADXRNA_GetNumData()\n{\n\tmwRnaGetNumData();\n}","Sint32 ADXRNA_GetNumData(ADXRNA rna)\n{\n\treturn mwRnaGetNumData((struct MWRNA*)rna);\n}")
        s=replace(s,"mwRnaSetStmHdInfo(rna, b, &r);","mwRnaSetStmHdInfo((struct MWRNA*)rna, b, &r);")
    if name == "mw_rna.c":
        s=replace(s,"typedef struct {\n\tSint8 used;\n\tunion {","typedef struct MWRNA {\n\tSint8 used;\n\tunion {")
        s=replace(s,"extern void wxCrsLock(Sint32 *state);","extern void wxCrsLock(void);")
        s=replace(s,"extern void wxCrsUnlock(Sint32 *state);","extern void wxCrsUnlock(void);")
        s=s.replace("wxCrsLock(&lock);","wxCrsLock();").replace("wxCrsUnlock(&lock);","wxCrsUnlock();")
    # Il server salta slot !=1. Pubblicare solo handle completi e rimuovere
    # prima della distruzione, su PPC multicore (originale era single-core).
    if name == "adx_tlk.c":
        s=replace(s,"void ADXT_Stop(ADXT adxt)\n{","void ADXT_Stop(ADXT adxt)\n{\n\tif (!adxt) return;\n\tADXCRS_Lock();\n\tSint8 active=adxt->used;\n\tif (active==1) adxt->used=2;")
        s=replace(s,"ADXT_StopWithoutLsc(adxt);\n}","ADXT_StopWithoutLsc(adxt);\n\tif (active==1) adxt->used=1;\n\tADXCRS_Unlock();\n}")
        s=replace(s,"if (ahxdetachfunc != 0)\n\t\tahxdetachfunc(adxt);\n\tif (adxt->used == 1)\n\t\tADXT_Stop(adxt);","ADXCRS_Lock();\n\tSint8 active=adxt->used;\n\tif (!active) { ADXCRS_Unlock(); return; }\n\tadxt->used=2;\n\tADXCRS_Unlock();\n\tif (ahxdetachfunc != 0) ahxdetachfunc(adxt);\n\tif (active==1) ADXT_Stop(adxt);")
        s=replace(s,"wk = (Sint8 *)(((Uint32)work + 63) & 0xffffffc0);","if (!work || maxnch<1 || maxnch>2 || worksize<63+maxnch*0x40c0+0x24+2048) return 0;\n\twk = (Sint8 *)(((Uint32)work + 63) & 0xffffffc0);")
        s=replace(s,"for (i = 0; i < 16; i++) {\n\t\tif (!adxt_obj[i].used)","ADXCRS_Lock();\n\tfor (i = 0; i < 16; i++) {\n\t\tif (!adxt_obj[i].used)")
        s=replace(s,"if (i == 16)\n\t\treturn 0;\n\tadxt = &adxt_obj[i];\n\tmemset(adxt, 0, sizeof(ADX_TALK));","if (i == 16) { ADXCRS_Unlock(); return 0; }\n\tadxt = &adxt_obj[i];\n\tmemset(adxt, 0, sizeof(ADX_TALK));\n\tadxt->used=2;\n\tADXCRS_Unlock();")
        s=replace(s,"adxt->used = 1;\n\tadxt->trp = 0;","adxt->trp = 0;")
        s=replace(s,"adxt->time_ofst = 0;\n\treturn adxt;","adxt->time_ofst = 0;\n\tADXCRS_Lock();\n\tadxt->used=1;\n\tADXCRS_Unlock();\n\treturn adxt;")
        # La tabella ADXT non e' l'unica visitata dai server: anche SJD e
        # RNA si pubblicano indipendentemente. Conserva la lock ricorsiva
        # durante l'allocazione dei sotto-oggetti e la distruzione, invece
        # di affidarsi soltanto allo slot ADXT used=2. I percorsi WXCI di
        # attesa I/O rilasciano e ripristinano esplicitamente le lock.
        s=replace(s,"adxt->used=2;\n\tADXCRS_Unlock();\n\tif (ahxdetachfunc", "adxt->used=2;\n\tif (ahxdetachfunc")
        s=replace(s,"LSC_Destroy(adxt->lsc);\n\tADXCRS_Lock();", "LSC_Destroy(adxt->lsc);")
        s=replace(s,"adxt->used=2;\n\tADXCRS_Unlock();\n\tadxt->maxnch", "adxt->used=2;\n\tadxt->maxnch")
        # ADXT_Destroy prende una lock ricorsiva propria e rilascia quella;
        # il chiamante Create deve rilasciare ancora la sua anche su errore.
        s,n=re.subn(r"(ADXT_Destroy\(adxt\);\n)(\s*)(return 0;)", r"\1\2ADXCRS_Unlock();\n\2\3",s)
        if n!=5: raise ValueError(f"ADX Create teardown: expected 5, found {n}")
        s=replace(s,"adxt->time_ofst = 0;\n\tADXCRS_Lock();\n\tadxt->used=1;", "adxt->time_ofst = 0;\n\tadxt->used=1;")
    # ADXSTM_Init/Finish e ADXXB_Setup/Shutdown sono due proprietari
    # dello stesso CVFS: il primo finish non deve invalidare handle LSC.
    if name == "adx_stmc.c":
        s=replace(s,"Sint32 ADXSTM_Init(void)\n{\n\tmemset","Sint32 ADXSTM_Init(void)\n{\n\tcvFsInit();\n\tmemset")
        s=replace(s,"Sint32 i;\n\tfor (i = 0; i < adxstmf_rtim_num; i++) {","Sint32 i;\n\tif (!fh || !sj || base<0 || size<0 || adxstmf_rtim_num<0 || adxstmf_rtim_ofst<0 || adxstmf_rtim_ofst>40 || adxstmf_rtim_num>40-adxstmf_rtim_ofst) return 0;\n\tfor (i = 0; i < adxstmf_rtim_num; i++) {")
        # EOF fisico e EOS logico sono distinti: ADXT mette eosSct=INT_MAX
        # sui file non-loop dopo il decode header. Confrontare tell con EOS
        # invece che size lasciava il server stat=2 per sempre all'EOF.
        s=replace(s,"Sint32 ADXSTM_Init(void)\n{","static Sint32 adxstm_file_sectors(const ADX_STM *stm)\n{\n\treturn stm->size / 2048 + (stm->size % 2048 != 0);\n}\n\nSint32 ADXSTM_Init(void)\n{")
        s=replace(s,"stm->eosSct = (stm->size + 0x7ff) / 2048;","stm->eosSct = adxstm_file_sectors(stm);")
        s=replace(s,"n = (stm->size + 0x7ff) / 2048;","n = adxstm_file_sectors(stm);")
        s=replace(s,"if (ADXSTM_Tell(stm) >= (stm->size + 0x7ff) / 0x800)","if (ADXSTM_Tell(stm) >= adxstm_file_sectors(stm))")
        # Non spezzare il loop: la callback EOS puo' aver gia' ricercato
        # l'inizio del loop. Si ricalcola tell DOPO la callback come l'originale.
        s=replace(s,"if (stm->busy == 0) {\n\t\tif (sj != 0", "if (stm->busy == 0 && stm->stat == 2) {\n\t\tif (sj != 0")
        s=replace(s,"pos = stm->eosSct;\n\t\t\t\tpos -= ADXSTM_Tell(stm);","pos = stm->eosSct;\n\t\t\t\tif (pos > adxstm_file_sectors(stm)) pos=adxstm_file_sectors(stm);\n\t\t\t\tpos -= ADXSTM_Tell(stm);")
        s=replace(s,"if (n == 0) {\n\t\t\t\t\tsj->vtbl->UngetChunk","if (n <= 0) {\n\t\t\t\t\tsj->vtbl->UngetChunk")
        s=replace(s,"cvFsTell(stm->fh);\n\t}\n\treturn stm;","cvFsTell(stm->fh);\n\t} else cvFsClose(fh);\n\treturn stm;",2)
    if name == "adx_tlk2.c":
        s=replace(s,"(void)adxt_build;\n\tADXT_Stop(adxt);\n\tADXCRS_Lock();\n\tadxt->stm","(void)adxt_build;\n\tif (!adxt) return;\n\tADXT_Stop(adxt);\n\tADXCRS_Lock();\n\tif (adxt->used!=1) { ADXCRS_Unlock(); return; }\n\tadxt->used=2;\n\tadxt->ercode=0;\n\tadxt->stm")
        s=replace(s,"if (adxt->stm == 0) {\n\t\tADXCRS_Unlock();\n\t\tADXERR_CallErrFunc2(\"E8101205 ADXT_StartFname: can't open \", fname);\n\t\tADXCRS_Unlock();\n\t\treturn;\n\t}","if (adxt->stm == 0) {\n\t\tadxt->ercode=-1; adxt->used=1;\n\t\tADXCRS_Unlock();\n\t\tADXERR_CallErrFunc2(\"E8101205 ADXT_StartFname: can't open \", fname);\n\t\treturn;\n\t}")
        s=replace(s,"adxt->lnkflg = 0;\n\tADXCRS_Unlock();","adxt->lnkflg = 0;\n\tadxt->used=1;\n\tADXCRS_Unlock();")
    # I prototipi CRT x86 (unsigned int) sono ridondanti: usa quelli C standard.
    s=re.sub(r"^extern [^\n]*\b(memcpy|memset|memcmp|strlen|strncpy|strncat|strncmp|malloc|free|realloc)\([^\n]*\);\n","",s,flags=re.M)
    return s

ENDIAN = """#ifndef CRI_BE_H
#define CRI_BE_H
// I dati ADX sono BE anche su un host LE; nessun load disallineato.
static inline Uint16 cri_read_be16(const void *p) {
    const Uint8 *b = (const Uint8*)p;
    return (Uint16)(((Uint16)b[0] << 8) | b[1]);
}
static inline Uint32 cri_read_be32(const void *p) {
    const Uint8 *b = (const Uint8*)p;
    return ((Uint32)b[0]<<24)|((Uint32)b[1]<<16)|((Uint32)b[2]<<8)|b[3];
}
static inline Uint16 cri_read_le16(const void *p) {
    const Uint8 *b = (const Uint8*)p;
    return (Uint16)(((Uint16)b[1] << 8) | b[0]);
}
#define CRI_BE16(p) cri_read_be16(p)
#define CRI_BE16S(p) cri_read_be16(p)
#define CRI_BE32(p) cri_read_be32(p)
#define CRI_LE16(p) cri_read_le16(p)
#endif
"""

def native_ext(s):
    s=replace(s,"extern void *memset(void *, int, unsigned int);","#include <string.h>")
    s=replace(s,"extern void cvFsEntryErrFunc(void (*func)(void *obj, Char8 *msg), void *obj);","extern void cvFsInit(void);\nextern void cvFsEntryErrFunc(void (*func)(void *obj, const char *msg), void *obj);")
    s=replace(s,"extern Sint32 cvFsAddDev(const char *name, void (*func)(), void *arg);","extern void cvFsAddDev(const char *name, void *(*func)(void), void *arg);")
    s=replace(s,"extern void cvFsSetDefDev(const char *name);","extern void cvFsSetDefDev(char *name);")
    s=replace(s,"extern void mfCiGetInterface();","extern void *mfCiGetInterface(void);")
    s=replace(s,"extern void wxCiGetInterface();","extern void *wxCiGetInterface(void);")
    s=replace(s,"extern void wxCiSetRootDir(Sint32 buf);","extern void wxCiSetRootDir(char *buf);")
    s=replace(s,"extern void mwRnaSetupSnd(Sint32 a, Sint32 b);","struct MWRNA_LIB_IF;\nextern void mwRnaSetupSnd(struct MWRNA_LIB_IF *, void *);")
    s=replace(s,"extern Sint32 SVM_SetCbSvr(Sint32 id, void (*func)(void *obj), void *obj);","extern Sint32 SVM_SetCbSvr(Sint32 id, Sint32 (*func)(void *obj), void *obj);")
    s=replace(s,"extern void LSC_Destroy(void *lsc);","extern void LSC_Destroy(void *lsc);\nextern void LSC_EntryErrFunc(void (*func)(void *, Char8 *), void *);\nextern void ADXSTM_Close(ADXSTM);\nextern Sint32 ADXRNA_GetNumRoom(void);\nextern Sint32 ADXT_GetNumChan(ADXT);")
    return s

def materialize(src, out, commons):
    out.mkdir(parents=True, exist_ok=True)
    for p in sorted(src.glob("*.c")):
        s=transform(p.name,p.read_text(encoding="latin1"))
        (out/p.name).write_text(s,encoding="latin1")
    # Quote include ricerca prima nella directory generata; copia anche gli header
    # intermedi per evitare che cri_lsc/cri_adxb riaprano cri_ext originale.
    for p in sorted(src.glob("*.h")):
        if p.name.startswith("fold_") or p.name=="cri_be.h": continue
        s=p.read_text(encoding="latin1")
        if p.name=="cri_ext.h": s=native_ext(s)
        (out/p.name).write_text(s,encoding="latin1")
    (out/"cri_be.h").write_text(ENDIAN,encoding="utf-8")
    fields=re.findall(r"^COMM\s+NEAR\s+_(\w+):BYTE:(\d+)",commons.read_text(encoding="latin1"),re.M)
    if len(fields)<50 or len(dict(fields))!=len(fields):
        raise ValueError("CRI common manifest invalido")
    (out/"cri_commons.c").write_text("/* Commons originali PPC32, senza raddoppio x64. */\n"+"\n".join(
        f"__attribute__((common,aligned(16))) unsigned char {name}[{int(size)}];" for name,size in fields)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--src",type=Path,required=True)
    p.add_argument("--out",type=Path,required=True)
    p.add_argument("--commons",type=Path,required=True)
    a=p.parse_args()
    materialize(a.src,a.out,a.commons)
