#!/usr/bin/env python3
"""Copertura dei provider originali JSRF/MUSASHI, non una percentuale di gameplay."""
import argparse,collections,json,re
from pathlib import Path

def analyze(repo,prepared):
    manifest=json.loads((prepared/"manifest.json").read_text())
    if not manifest["native_endian"] or not manifest["native_renderer"]:
        raise ValueError("Richiede staging nativo completo")
    roles={f["path"]:f["role"] for f in manifest["files"]}
    tool=repo/"ports/xbox360/game_build"
    audio=set(re.findall(r"(?:JSRF|MUSASHI)/[\w/]+\.cpp",(tool/"audio_game_runtime.cmake").read_text()))
    m=re.search(r"set\(_units\s+([^)]*)\)",(tool/"renderer_runtime.cmake").read_text())
    if not m:raise ValueError("Registro renderer originale mancante")
    renderer={"MUSASHI/"+name+".cpp" for name in m.group(1).split()}
    core_cmake=(tool/"CMakeLists.txt").read_text()
    extra_core=re.search(r"target_sources\(jet2_game_core\s+PRIVATE\s+([^)]*)\)",core_cmake)
    if not extra_core: raise ValueError("Registro math nativo originale mancante")
    core_math=set(re.findall(r"MUSASHI/[\w/]+\.cpp",extra_core.group(1)))
    if len(core_math)!=5: raise ValueError("Registro math nativo inatteso")
    counts=collections.Counter(); result=[]; missing=[]; fold=[]
    original=repo/"Jet2Decomp/src"
    for prefix in ("JSRF","MUSASHI"):
        for path in sorted((original/prefix).rglob("*.cpp")):
            rel=path.relative_to(original).as_posix()
            if path.name.startswith(("fold_","unwind_")):
                fold.append(rel); continue
            role=roles.get(rel)
            if rel in core_math:
                provider="core"
            elif role in ("core","bootstrap","native-data"):
                provider=role
            elif rel in renderer:
                provider="renderer"
            elif rel in audio:
                provider="audio"
            else:
                provider="missing";missing.append(rel)
            counts[provider]+=1
            result.append({"path":rel,"provider":provider})
    return {"original_tu":len(result),"original_by_provider":dict(sorted(counts.items())),
            "excluded_layout_filler":len(fold),"missing":missing,"units":result}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo",type=Path,default=Path(__file__).resolve().parents[3])
    parser.add_argument("--prepared",type=Path,required=True)
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    report=analyze(args.repo.resolve(),args.prepared.resolve())
    if args.output:
        with args.output.open("x",encoding="utf-8") as file:
            json.dump(report,file,indent=2,sort_keys=True);file.write("\n")
    print("JET2_ORIGINAL_PROVIDER_COVERAGE",report["original_tu"],report["original_by_provider"],"layout filler esclusi",report["excluded_layout_filler"])
    if report["missing"]:
        print("Provider mancanti:",", ".join(report["missing"]))
        raise SystemExit(1)

if __name__=="__main__":
    main()
