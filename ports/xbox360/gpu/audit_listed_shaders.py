#!/usr/bin/env python3
"""Audit dei veri shader baseline già elencati dal renderer Jet2."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from collections import Counter
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from compile_hlsl_xenos import compile_stage, ShaderError

HERE=Path(__file__).resolve().parent
def run(args,**kw):
    p=subprocess.run([str(x) for x in args],capture_output=True,text=True,**kw)
    if p.returncode:
        raise ShaderError((p.stderr or p.stdout or f"exit {p.returncode}").strip())
    return p.stdout

def export_sources(repo,cxx,tmp,source_dir):
    host=repo/"host"
    source=(host/"shaders.cpp").read_text()
    # host.h contiene dipendenze del titolo che qui non servono; il
    # generatore effettivo è identico (solo include rimosso).
    if source.count('#include "host.h"')!=1:
        raise ShaderError("include host.h cambiato: aggiornare harness")
    source=source.replace('#include "host.h"','#include <cstdlib>')
    (tmp/"shaders.cpp").write_text(source)
    (tmp/"windows.h").write_text((HERE/"shader_audit_windows.hpp").read_text())
    exe=tmp/"generator"
    run([cxx,"-std=c++20","-O2","-I",tmp,"-I",host,tmp/"shaders.cpp",
        HERE/"shader_audit_export.cpp","-o",exe])
    run([exe,source_dir])
    rows=[]
    for line in (source_dir/"inventory.tsv").read_text().splitlines():
        stage,index,status,file=line.split("\t")
        rows.append({"stage":stage,"index":int(index),"status":status,"file":file})
    return rows

def audit_one(row,sources,outputs,dxc,val,xost):
    row=dict(row)
    if row["status"]!="ready":
        return row
    stage=row["stage"]
    name=f"{stage}_{row['index']}"
    try:
        words,info=compile_stage(dxc,val,(sources/row["file"]).read_text(),stage)
    except (ShaderError,subprocess.CalledProcessError) as e:
        row["status"]="spirv-failed";row["error"]=str(e)[-2000:];return row
    row["spirv"]=info
    row["status"]="spirv-pass"
    spv=outputs/(name+".spv")
    spv.write_bytes(struct.pack("<"+"I"*len(words),*words))
    if xost:
        try:
            run([sys.executable,"-m","xsc.lower",spv,"-o",outputs/(name+".bin"),
                "--pixel-registers","64","--vertex-registers","64","--optimize"],cwd=xost)
            row["status"]="xenos-pass"
        except ShaderError as e:
            row["status"]="xenos-failed";row["error"]=str(e)[-2000:]
    return row

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--repo",type=Path,required=True)
    parser.add_argument("--dxc",required=True)
    parser.add_argument("--spirv-val",required=True)
    parser.add_argument("--cxx",default="c++")
    parser.add_argument("--xost",type=Path,help="xsdk/xenos-toolchain; richiede make build/host/libxsc.so")
    parser.add_argument("--out",type=Path,required=True)
    parser.add_argument("--keep-compiled",action="store_true")
    parser.add_argument("--jobs",type=int,default=4)
    parser.add_argument("--limit",type=int,default=0,help="0=non limitare; altrimenti numero di shader per stage")
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="jet2-shader-audit-") as temp:
        tmp=Path(temp)
        sources=tmp/"sources"
        rows=export_sources(args.repo.resolve(),args.cxx,tmp,sources)
        counts=Counter()
        selected=[]
        for row in rows:
            if row["status"]=="ready":
                counts[row["stage"]]+=1
                if args.limit and counts[row["stage"]]>args.limit:
                    row["status"]="not-selected"
            selected.append(row)
        outputs=args.out.resolve()/"compiled" if args.keep_compiled else tmp/"compiled"
        outputs.mkdir(parents=True,exist_ok=True)
        with ThreadPoolExecutor(max_workers=max(1,args.jobs)) as pool:
            result=list(pool.map(lambda row:audit_one(row,sources,outputs,args.dxc,args.spirv_val,
                args.xost.resolve() if args.xost else None),selected))
        summary={}
        for stage in ("vs","ps"):
            summary[stage]=dict(Counter(r["status"] for r in result if r["stage"]==stage))
        report={"tools":{"dxc":run([args.dxc,"--version"]).strip(),"spirv-val":run([args.spirv_val,"--version"]).strip()},
                "summary":summary,"shaders":result}
        (args.out/"shader_audit.json").write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
        print(json.dumps(summary,indent=2))
    # Audit deve poter riportare i fallimenti parziali, non venderli come gate verde.
    return int(any(r["status"] in ("spirv-failed","xenos-failed") for r in result))
if __name__=="__main__":
    raise SystemExit(main())
