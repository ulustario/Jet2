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

def materialize(src, out, commons):
    out.mkdir(parents=True, exist_ok=True)
    for p in sorted(src.glob("*.c")):
        s=transform(p.name,p.read_text(encoding="latin1"))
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
