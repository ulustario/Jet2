#!/usr/bin/env python3
"""Compila separatamente le unità della coda di port, senza fare linking fittizi."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared", required=True, type=Path)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--flag", action="append", default=[],
                        help="Ripetibile, usare --flag=-m...")
    parser.add_argument("--jobs", type=int, default=4)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--all", action="store_true", help="Ogni TU della source tree")
    selection.add_argument("--bootstrap", action="store_true", help="Solo nucleo avvio originale")
    selection.add_argument("--closure", action="store_true", help="Unità da collegare al bootstrap")
    selection.add_argument("--native-data", action="store_true", help="Audit loader del profilo BE nativo")
    selection.add_argument("--menu-batch", action="store_true", help="Audit gruppo menu/missione originale")
    selection.add_argument("--play-batch", action="store_true", help="Audit gioco HUD/Player/Stage/Graffiti")
    selection.add_argument("--actor-batch", action="store_true", help="Audit gruppo attori originali")
    selection.add_argument("--unreviewed-prefix", action="append", default=[], help="Solo TU ancora fuori dal batch; ripetibile")
    parser.add_argument("--exclude-fold", action="store_true", help="Esclude filler fold_/unwind_ x86")
    parser.add_argument("--offset", type=int, default=0)
    parser.add_argument("--limit", type=int, default=0, help="0 = nessun limite")
    parser.add_argument("--output", type=Path, help="Nuovo file JSON; stdout se omesso")
    parser.add_argument("--fail-on-blocked", action="store_true")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs deve essere positivo")
    prepared = args.prepared.resolve()
    manifest = json.loads((prepared / "manifest.json").read_text())
    root = prepared / "src"
    compat = prepared / "compat"
    for name, digest in manifest["legacy_headers"].items():
        if hashlib.sha256((compat / "jet2_legacy" / name).read_bytes()).hexdigest() != digest:
            raise ValueError("Dichiarazione legacy alterata: " + name)
    shim = Path(__file__).resolve().parent / "include"
    records = {r["path"]: r for r in manifest["files"]}
    if args.all:
        units = sorted(r["path"] for r in records.values() if r["role"] in ("core","bootstrap","batch-audit","closure-audit","menu-audit","actor-audit","native-data","audit-unit"))
    elif args.bootstrap:
        units = manifest["bootstrap"]
    elif args.closure:
        units = manifest["closure"]
    elif args.native_data:
        units=manifest["native_data"]
        if not units: parser.error("Preparare prima --native-endian")
    elif args.menu_batch:
        units=manifest["menu_batch"]
    elif args.play_batch:
        units=manifest["play_batch"]
    elif args.actor_batch:
        units=manifest["actor_batch"]
    elif args.unreviewed_prefix:
        units = sorted(r["path"] for r in records.values() if r["role"]=="audit-unit" and any(r["path"].startswith(p) for p in args.unreviewed_prefix))
    else:
        units = manifest["candidate_batch"]
    if args.exclude_fold:
        units=[u for u in units if not Path(u).name.startswith(("fold_","unwind_"))]
    if args.offset<0 or args.limit<0:
        parser.error("offset/limit non negativi")
    units = units[args.offset:args.offset+args.limit if args.limit else None]
    for rel in units:
        file = (root / rel).resolve()
        if root.resolve() not in file.parents or hashlib.sha256(file.read_bytes()).hexdigest() != records[rel]["sha256"]:
            raise ValueError("Sorgente preparato cambiato: " + rel)
    version = subprocess.run([args.compiler, "--version"], check=True,
                             text=True, capture_output=True).stdout.splitlines()[0]
    with tempfile.TemporaryDirectory(prefix="jet2-audit-") as temp:
        def compile_one(rel):
            obj = Path(temp) / (hashlib.sha256(rel.encode()).hexdigest() + ".o")
            cmd = [args.compiler, "-std=c++17", "-Wno-write-strings",
                   "-fkeep-inline-functions", "-ffunction-sections", "-fdata-sections", "-ffp-contract=off", "-fno-strict-aliasing",
                   "-fmax-errors=5", "-I" + str(shim), "-I" + str(compat), "-I" + str(compat / "jet2_legacy"), "-include", "xtl_calling.hpp", *args.flag, "-c", str(root / rel),
                   "-o", str(obj)]
            try:
                p = subprocess.run(cmd, text=True, errors="replace", capture_output=True, timeout=90)
            except subprocess.TimeoutExpired:
                return dict(path=rel, role=records[rel]["role"], compiled=False,
                            diagnostics=["timeout: 90 seconds"])
            diagnostics = [line.replace(str(root) + "/", "") for line in p.stderr.splitlines()
                           if "error:" in line or "fatal error:" in line]
            if p.returncode and not diagnostics:
                diagnostics = p.stderr.replace(str(root) + "/", "").splitlines()[:8]
            return dict(path=rel, role=records[rel]["role"], compiled=p.returncode == 0,
                        diagnostics=diagnostics)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            result = list(pool.map(compile_one, units))
    causes = Counter(r["diagnostics"][0].split("error:",1)[-1].strip() if r["diagnostics"] else "errore senza diagnostica" for r in result if not r["compiled"])
    report = dict(compiler=version, flags=args.flag, units=result, first_causes=dict(causes.most_common()),
                  passed=sum(r["compiled"] for r in result),
                  blocked=sum(not r["compiled"] for r in result))
    data = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if args.output:
        with args.output.open("x", encoding="utf-8") as file:
            file.write(data)
    else:
        print(data, end="")
    if args.fail_on_blocked and report["blocked"]:
        raise SystemExit(1)
    if any(not r["compiled"] and r["role"] in ("core","bootstrap") for r in result):
        raise SystemExit(2)

if __name__ == "__main__":
    main()
