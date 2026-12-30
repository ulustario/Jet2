#!/usr/bin/env python3
"""Genera il fetch FVF originale di Jet2 per la CPU Xbox 360."""
import argparse
import re
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT))
sys.dont_write_bytecode=True
import build

def extract():
    src=(ROOT/"host/device.cpp").read_text(encoding="latin-1")
    structs=[]
    for name in ("Slot","VertexLayout"):
        match=re.search(r"^struct "+name+r" \{[\s\S]*?^\};",src,re.M)
        if not match: raise RuntimeError("layout host mancante: "+name)
        structs.append(match.group(0))
    wanted=("TypeSize","LayoutFromFvf","FetchAttribute")
    funcs={}
    for name,a,b in build.functions(src):
        if name in wanted:
            if name in funcs: raise RuntimeError("funzione host duplicata: "+name)
            funcs[name]=src[a:b]
    if set(funcs)!=set(wanted): raise RuntimeError("fetch/layout host incompleto")
    return """// Generato da host/device.cpp: non modificare.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace jet2::xbox360::fvf::desktop {
using BYTE=std::uint8_t;
using WORD=std::uint16_t;
using DWORD=std::uint32_t;
using UINT=std::uint32_t;
using SHORT=std::int16_t;
using uint16_t=std::uint16_t;
using int32_t=std::int32_t;
"""+"\n\n".join(structs+[funcs[n] for n in wanted])+"\n} // namespace\n"

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    out=p.parse_args().out
    out.mkdir(parents=True,exist_ok=True)
    (out/"fvf_host.inc").write_text(extract(),encoding="latin-1")
