#!/usr/bin/env python3
"""Confronto host x86 LE della porta S3 con il corpo originale.

Il reference conserva gli accessi typed x86 originali (solo fixture complete,
non eseguire su PPC). Il target usa sempre la variante sicura LE.
"""
import argparse, platform, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/"ports/xbox360/game_build"))
sys.dont_write_bytecode=True
from native32_xgraphics import apply_xgraphics_fixups

def reference(src):
    src=src.replace('#include "segments.h"\n#include <xtl.h>\n#include <xgraphics.h>\n#include <math.h>\n#include <crtdbg.h>','#include "native_xgraphics_abi.hpp"')
    a=src.index("_inline unsigned getNrOfShifts(");b=src.index("\n}",a)+2
    src=src[:a]+"static inline unsigned getNrOfShifts(DWORD mask){return mask?unsigned(__builtin_ctz(mask)):0;}"+src[b:]
    src=src.replace("min(dwHeight-y,4)","((int)dwHeight-y<4?(int)dwHeight-y:4)")
    src=src.replace("min(dwWidth-x,4)","((int)dwWidth-x<4?(int)dwWidth-x:4)")
    src=src.replace("unsigned short(floor(","static_cast<unsigned short>(floor(")
    src=src.replace("BOOL bPreMultiply = dwFlags & XGCOMPRESS_PREMULTIPLY;","BOOL bPreMultiply=(dwFlags&1)!=0;")
    # Solo flag 0/1 osservate dal gioco e usate dal test, senza ipotizzare SDK.
    a=src.index("    if( dwFlags & XGCOMPRESS_NEEDALPHA0 )")
    b=src.index("    dwWidthInBytes",a);src=src[:a]+src[b:]
    return src.replace("XGCompressRect","XGCompressRectReference").replace("GetFormatInfo","GetFormatInfoReference")

def main():
    args=argparse.ArgumentParser()
    args.add_argument("--cxx",default="g++")
    ns=args.parse_args()
    if platform.machine().lower() not in ("x86_64","amd64","i686") or sys.byteorder!="little":
        raise SystemExit("reference test richiede host x86 little-endian")
    base=ROOT/"Jet2Decomp/src"
    with tempfile.TemporaryDirectory() as tmp:
        tmp=Path(tmp);paths=[]
        for name in ("s3_intrf","s3_quant"):
            rel="XDK/XGraphics/"+name+".cpp"
            src=(base/rel).read_text(encoding="latin-1")
            path=tmp/(name+".cpp");path.write_text(apply_xgraphics_fixups(rel,src),encoding="latin-1");paths.append(str(path))
        ref=tmp/"reference.cpp";ref.write_text(reference((base/"XDK/XGraphics/s3_intrf.cpp").read_text(encoding="latin-1")),encoding="latin-1");paths.append(str(ref))
        test=ROOT/"ports/xbox360/simd/xgraphics_reference_differential.cpp"
        exe=tmp/"s3diff"
        subprocess.run([ns.cxx,"-std=c++17","-D__stdcall=","-O1","-fno-strict-aliasing","-fno-fast-math","-ffp-contract=off",
            "-I",str(ROOT/"ports/xbox360/game_build/include"),*paths,str(test),"-o",str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
if __name__=="__main__":main()
