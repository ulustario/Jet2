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
    wanted=("TypeSize","LayoutFromFvf","FetchAttribute","ParseDeclaration")
    funcs={}
    # Il file completo ora contiene rami preprocessor desktop/360 con
    # graffe mutualmente esclusive: il parser top-level, che non esegue
    # il preprocessore, può inglobare TypeSize/ParseDeclaration ecc.
    # Isolare ciascuna definizione originale tramite firma ancorata e
    # chiusura top-level, poi verificarla ancora col parser condiviso.
    for name in wanted:
        matches=list(re.finditer(r"^static (?:UINT|void) "+re.escape(name)+r"\([^\n]*\) \{[\s\S]*?^\}",src,re.M))
        if len(matches)!=1:
            raise RuntimeError(f"fetch/layout host: {name}, definizioni trovate {len(matches)}")
        body=matches[0].group()
        parsed=build.functions(body)
        if parsed!=[(name,0,len(body))]:
            raise RuntimeError(f"fetch/layout host: definizione incompleta {name}")
        funcs[name]=body
    # Fetch originale, ma PPC richiede accessi non allineati sicuri e
    # sign-extension esplicita: signed left shift su packed11/11/10 è UB.
    fetch=funcs["FetchAttribute"]
    def replace_one(before,after,count=1):
        nonlocal fetch
        if fetch.count(before)!=count: raise RuntimeError("forma FetchAttribute cambiata")
        fetch=fetch.replace(before,after)
    replace_one("const float * f = (const float *)source;",
                "float f[4]={}; memcpy(f,source,type==0x72?12:4*n);",4)
    replace_one("DWORD c = *(const DWORD *)source;","DWORD c; memcpy(&c,source,4);")
    replace_one("""\t\t\tfor (int k = 0; k < n; k++)
\t\t\t\tv[k] = kind == 1 ? std::max(((const SHORT *)source)[k] * (1.0f / 32767), -1.0f)
\t\t\t\t     : kind == 5 ? (float)((const SHORT *)source)[k] : source[k] * (1.0f / 255);""", """\t\t\tfor (int k = 0; k < n; k++) {
                if (kind == 4) v[k]=source[k]*(1.0f/255);
                else { SHORT x; memcpy(&x,source+2*k,2);
                    v[k]=kind==1?std::max(x*(1.0f/32767),-1.0f):float(x); }
            }""")
    replace_one("""int32_t p = *(const int32_t *)source;
\t\t\tout[0] = (float)(p << 21 >> 21) * (1.0f / 1023);
\t\t\tout[1] = (float)(p << 10 >> 21) * (1.0f / 1023);
\t\t\tout[2] = (float)(p >> 22) * (1.0f / 511);""", """DWORD p; memcpy(&p,source,4);
            auto sign = [](DWORD x,unsigned n) { const DWORD m=(DWORD(1)<<n)-1;
                const int v=int(x&m); return (v & (1<<(n-1))) ? v-(1<<n) : v; };
            out[0]=float(sign(p,11))*(1.0f/1023);
            out[1]=float(sign(p>>11,11))*(1.0f/1023);
            out[2]=float(sign(p>>22,10))*(1.0f/511);""")
    funcs["FetchAttribute"]=fetch
    # Header condiviso: il percorso fixed-only non chiama ParseDeclaration.
    for name in funcs:
        funcs[name]=funcs[name].replace("static ", "static inline ", 1)
    return """// Generato da host/device.cpp: non modificare.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
#include <utility>
namespace jet2::xbox360::fvf::desktop {
using BYTE=std::uint8_t;
using WORD=std::uint16_t;
using DWORD=std::uint32_t;
using UINT=std::uint32_t;
using SHORT=std::int16_t;
using uint16_t=std::uint16_t;
using int32_t=std::int32_t;
"""+"\n\n".join(structs+["struct VertexShaderObject { VertexLayout layout; std::vector<std::pair<DWORD,std::vector<float>>> constants; };"]+[funcs[n] for n in wanted])+"\n} // namespace\n"

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    out=p.parse_args().out
    out.mkdir(parents=True,exist_ok=True)
    (out/"fvf_host.inc").write_text(extract(),encoding="latin-1")
