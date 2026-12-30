#!/usr/bin/env python3
"""Stage-tagged HLSL capture dalla funzione JSRF_DUMP già presente in Jet2.
Uso locale e privato su una copia legittima, mai da CI pubblico.
"""
import argparse
import os
from pathlib import Path
import re
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--repo",type=Path,required=True,help="checkout pubblico da non contaminare")
    parser.add_argument("--dump-log",type=Path,required=True)
    parser.add_argument("--dump-dir",type=Path,required=True)
    parser.add_argument("--out",type=Path,required=True)
    parser.add_argument("--private-local",action="store_true")
    args=parser.parse_args()
    if not args.private_local or os.getenv("GITHUB_ACTIONS","").lower()=="true":
        raise SystemExit("Consentito solo localmente, non pubblicare catture.")
    root=args.repo.resolve()
    folder=args.dump_dir.resolve();out=args.out.resolve()
    if any(p.is_relative_to(root) for p in (folder,out,args.dump_log.resolve())) or out==folder:
        raise SystemExit("Input/output devono essere distinti e fuori dal checkout pubblico.")
    if not args.dump_log.is_file() or args.dump_log.is_symlink() or args.dump_log.stat().st_size>67108864:
        raise SystemExit("Log non regolare o troppo grande.")
    pattern=re.compile(r"\bdraw\s+(?:prog|fixed)\s+vs(\d+)\s+ps(\d+)\b")
    entries=set()
    with args.dump_log.open(encoding="utf-8",errors="replace") as log:
        for line in log:
            match=pattern.search(line)
            if match:
                v,p=map(int,match.groups())
                entries.update(((v,"vert"),(p,"frag")))
                if len(entries)>2048:raise SystemExit("Troppi shader.")
    if not entries:raise SystemExit("Nessuna coppia VS/PS verificabile dal log.")
    out.mkdir(parents=True,exist_ok=True)
    for i,stage in sorted(entries):
        src=folder/f"dump{i:03d}.hlsl"
        if src.is_symlink() or not src.is_file() or src.stat().st_size>1048576:
            raise SystemExit(f"Shader mancante o non regolare: dump{i:03d}")
        data=src.read_bytes().replace(b"\r\n",b"\n")
        if not data or b"\r" in data or b"\0" in data:raise SystemExit("Shader non testuale.")
        data.decode("utf-8")
        dst=out/f"dump{i:03d}.{stage}.hlsl"
        if dst.exists():
            if dst.is_symlink() or dst.read_bytes()!=data:raise SystemExit("Output non identico; non sovrascrivo.")
        else:
            with dst.open("xb") as file:file.write(data)
    print(f"Capture locale: {len(entries)} associazioni stage confermate. Non pubblicare questa cartella.")
if __name__=="__main__":main()
