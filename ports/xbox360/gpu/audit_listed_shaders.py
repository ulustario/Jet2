#!/usr/bin/env python3
"""Audit dei veri shader baseline già elencati dal renderer Jet2."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from collections import Counter
import json
import re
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

# Programma effettivo selezionato da CModel::DrawPlain nel progress del titolo.
# Leggere il sorgente originale dal gitlink, non copiare il microcodice qui.
PROGRESS_ORIGINAL_PIN="c4180434eeacf7bfb69ad82a97c52793a5bdaa8d"
PROGRESS_PROGRAM_PATH="src/JSRF/Effect/ModelShaders.cpp"
def progress_program_words(source):
    arrays=list(re.finditer(r"^DWORD\s+g_plainProgram0\[(\d+)\]\s*=\s*\{([^}]*)\};",source,re.MULTILINE))
    if len(arrays)!=1:
        raise ShaderError("g_plainProgram0: attesa una definizione originale")
    match=arrays[0]
    tokens=[t.strip() for t in match.group(2).split(",")]
    if tokens and not tokens[-1]:tokens.pop()
    if any(not re.fullmatch(r"(?:0x[0-9a-fA-F]+|[0-9]+)",t) for t in tokens):
        raise ShaderError("g_plainProgram0: token numerico inatteso")
    words=[int(t,16 if t.startswith("0x") else 10) for t in tokens]
    if int(match.group(1))!=50 or len(words)!=50 or any(w>0xffffffff for w in words) or words[0]!=0x000c2078 or words[-1]!=0:
        raise ShaderError("g_plainProgram0: lunghezza/header originali inattesi")
    program_id=0xcbf29ce484222325
    for w in words[1:49]:program_id=((program_id^w)*0x100000001b3)&0xffffffffffffffff
    if program_id!=0x220b221d34e309f7:
        raise ShaderError("g_plainProgram0: ID numerico originale inatteso")
    return words

# Programmi effettivamente selezionati da CLayeredModel::DrawPartsByMaterial
# per il materiale neutro sentinel FFFFFF (row[0][8]) e dal suo outline.
# Identità del gitlink già controllata in stage_progress_program.
LIVE_PLAYER_PROGRAMS=(
    ("g_layeredProgram08",138,0x00222078,0x044ad2dbcaf5a29a),
    ("g_scaledProgram0",126,0x001f2078,0xc9725b178834be76),
)
def live_player_program_words(source,name,count,header,program_id):
    pattern=rf"^DWORD\s+{name}\[(\d+)\]\s*=\s*\{{([^}}]*)\}};"
    arrays=list(re.finditer(pattern,source,re.MULTILINE))
    if len(arrays)!=1:raise ShaderError(f"{name}: definizione originale non univoca")
    tokens=[t.strip() for t in arrays[0][2].split(",")]
    if tokens and not tokens[-1]:tokens.pop()
    if any(not re.fullmatch(r"(?:0x[0-9a-fA-F]+|[0-9]+)",t) for t in tokens):
        raise ShaderError(f"{name}: token originale inatteso")
    words=[int(t,16 if t.startswith("0x") else 10) for t in tokens]
    if int(arrays[0][1])!=count or len(words)!=count or words[0]!=header or words[-1]!=0 or any(w>0xffffffff for w in words):
        raise ShaderError(f"{name}: dimensione/header originali inattesi")
    if (header>>16)*4+2!=count:raise ShaderError(f"{name}: lunghezza istruzioni inattesa")
    digest=0xcbf29ce484222325
    for w in words[1:-1]:digest=((digest^w)*0x100000001b3)&0xffffffffffffffff
    if digest!=program_id:raise ShaderError(f"{name}: ID numerico originale inatteso")
    return words

def stage_progress_program(repo,tmp):
    # Il gitlink e HEAD della submodule devono corrispondere al pin verificato.
    sub=repo/"Jet2Decomp"
    gitlink=run(["git","-C",repo,"ls-tree","HEAD","Jet2Decomp"]).split()
    if gitlink!=["160000","commit",PROGRESS_ORIGINAL_PIN,"Jet2Decomp"] or run(["git","-C",sub,"rev-parse","HEAD"]).strip()!=PROGRESS_ORIGINAL_PIN:
        raise ShaderError("gitlink Jet2Decomp non corrisponde al pin del programma progress")
    source=run(["git","-C",sub,"show",f"HEAD:{PROGRESS_PROGRAM_PATH}"])
    if (sub/PROGRESS_PROGRAM_PATH).read_text()!=source:
        raise ShaderError("sorgente ModelShaders.cpp modificato rispetto al gitlink")
    words=progress_program_words(source)
    (tmp/"progress_vertex_program.inc").write_text(
        "// Derivato dalla definizione originale g_plainProgram0, pin verificato.\n"
        "static constexpr DWORD progressVertexProgram[]={"+",".join(f"0x{v:08x}" for v in words)+"};\n")
    lines=["// Derivati dalle definizioni originali CLayeredModel, pin verificato."]
    for spec in LIVE_PLAYER_PROGRAMS:
        name=spec[0];values=live_player_program_words(source,*spec)
        lines.append("static constexpr DWORD "+name+"[]={"+",".join(f"0x{v:08x}" for v in values)+"};")
    (tmp/"live_player_vertex_programs.inc").write_text("\n".join(lines)+"\n")

def export_sources(repo,cxx,tmp,source_dir):
    host=repo/"host"
    stage_progress_program(repo,tmp)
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
