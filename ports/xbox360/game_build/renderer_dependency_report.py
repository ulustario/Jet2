#!/usr/bin/env python3
"""Inventario renderer: riusa link_inventory, separa backend reali e game."""
import argparse
from collections import Counter
import json
from pathlib import Path
from link_inventory import analyze

def domain(symbol):
    p=symbol["demangled"]
    if p.startswith(("D3D","Direct3D","XG")):return "gpu-device-api"
    if p.startswith(("XGetAVPack","XGetVideoFlags","XGetVideoStandard")):return "display-capabilities"
    if p.startswith(("GlobalAlloc","GlobalFree","LocalFree","KernelVirtual","VirtualProtect")):return "memory-abi"
    if p.startswith(("CloseHandle","CreateFile","KernelReadFile","GetFileSize","FlushFileBuffers","ReadFile")):return "file-abi"
    if p.startswith(("CloseFile(","ReadBytes(")):return "game-file-helpers"
    if p.startswith(("InitDrawPart","ReleaseDrawPart","CMGameGL::ClearDefaultViewport","DrawDebugExtras")):return "original-fold-alias"
    if p.startswith(("QueryPerformance","SetRect","CopyRect","_gcvt","wsprintf","wvsprintf")):return "system-abi"
    if symbol["group"]=="runtime-cxx" or p in ("atan2","exp2","clock_gettime","fegetround","log2","memcmp","memcpy",
        "memset","nearbyint","nearbyintf","sincos","sqrt","sqrtf"):return "runtime"
    return "game-or-other"

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--nm",default="nm");p.add_argument("--cxxfilt",default="c++filt")
    p.add_argument("--output",required=True,type=Path)
    p.add_argument("archives",type=Path,nargs="+")
    a=p.parse_args()
    report=analyze(a.nm,a.cxxfilt,a.archives)
    for symbol in report["symbols"]:symbol["domain"]=domain(symbol)
    report["renderer_domains"]=dict(Counter(s["domain"] for s in report["symbols"]))
    report["status"]="relocatable-dependency-inventory-not-a-game-link"
    a.output.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n",encoding="utf-8")
    print(report["renderer_domains"])

if __name__=="__main__":main()
