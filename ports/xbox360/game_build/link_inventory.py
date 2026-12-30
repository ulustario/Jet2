#!/usr/bin/env python3
"""Inventario di simboli esterni rimasti nel gruppo compilato, senza link simulato."""
import argparse
from collections import Counter
import json
from pathlib import Path
import subprocess

def collect(nm, archive):
    if not archive.is_file():
        raise ValueError(f"Archivio mancante: {archive.name}")
    output = subprocess.run([nm,"-g","-P",str(archive)],check=True,text=True,capture_output=True).stdout
    defined, undefined = set(),set()
    for line in output.splitlines():
        # Formato POSIX nm: symbol type [value [size]]. I nomi mangled non
        # contengono spazi; non usare -C prima del parsing.
        parts = line.split()
        if len(parts)<2 or len(parts[1])!=1 or line.endswith(":"):
            continue
        name, kind = parts[:2]
        if kind=="U":
            undefined.add(name)
        elif kind not in ("w","v","?"):
            defined.add(name)
    return defined,undefined

def category(name, pretty):
    if name.startswith(("__cxa","_Unwind","_ZSt","_Zn","_Zd","_ZTVN10__cxxabiv1")):
        return "runtime-cxx"
    if pretty.startswith(("D3D","Direct3D","XG","MGameGL","CMGameGL","CDrawFactory")):
        return "graphics"
    if pretty.startswith(("IDirectSound","DirectSound","ADX","Cri","cri","StartADX","ShutdownAdx")):
        return "audio"
    if pretty.startswith(("Kernel","Virtual","QueryPerformance","CreateFile","ReadFile","WriteFile","CloseHandle","Sleep","XGet","XInput","GetFile","SetFile","GetLastError")):
        return "system"
    if pretty.startswith(("MMatrix","MMath","Transform","PushMatrix","PopMatrix","Rotate","vDot","vDiff","vDist","Sin","Cos","ATan")):
        return "math"
    return "game-or-other"

def analyze(nm, filt, archives):
    all_defined, all_undefined=set(),set()
    per_archive=[]
    for archive in archives:
        defined,undefined=collect(nm,archive)
        all_defined.update(defined)
        all_undefined.update(undefined)
        per_archive.append({"archive":archive.name,"defined":len(defined),"undefined":len(undefined)})
    external=sorted(all_undefined-all_defined)
    if external:
        demangled=subprocess.run([filt],input="\n".join(external)+"\n",check=True,text=True,capture_output=True).stdout.splitlines()
    else:
        demangled=[]
    if len(external)!=len(demangled):
        raise ValueError("Output demangler incompleto")
    symbols=[dict(symbol=n,demangled=p,group=category(n,p)) for n,p in zip(external,demangled)]
    return dict(archives=per_archive,defined=len(all_defined),external_upper_bound=len(external),
                groups=dict(Counter(r["group"] for r in symbols)),symbols=symbols)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nm",default="nm")
    parser.add_argument("--cxxfilt",default="c++filt")
    parser.add_argument("--output",type=Path)
    parser.add_argument("archives",type=Path,nargs="+")
    args=parser.parse_args()
    report=analyze(args.nm,args.cxxfilt,args.archives)
    data=json.dumps(report,indent=2,sort_keys=True)+"\n"
    if args.output:
        with args.output.open("x",encoding="utf-8") as file:
            file.write(data)
    else:
        print(data,end="")

if __name__=="__main__":
    main()
