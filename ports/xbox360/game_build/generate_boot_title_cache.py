#!/usr/bin/env python3
"""Aggiunge nove tabelle cold-cache artificiali al preload di avvio."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

SIZE=4096  # Multiplo dei settori Xbox/NT; confronto copia byte-per-byte.
CACHE=Path("Media/Cache")
MARKER=b"JET2_TITLE_CACHE_FIXTURE_V1\n"

def records():
    for index in range(9):
        name=f"Payload{index:02}.bin"
        path=f"D:\\Media\\Cache\\{name}".encode("ascii")+b"\0"
        # SCacheTable: count, offset del vettore, primo offset stringa.
        table=(struct.pack("<III",1,8,12)+path).ljust(SIZE,b"\0")
        # Payload binario deterministico indipendente, un settore multiplo.
        payload=bytes((index*37+n*11+(n>>8)*19)&255 for n in range(SIZE))
        yield CACHE/f"Cache{index:02}.tbl",table
        yield CACHE/name,payload

def generate(base):
    from generate_boot_title_full_preload import generate as full_preload
    full_preload(base)
    fixture=base/"fixture"
    # Nessun marker di completamento, né file copiati, viene preseedato.
    cache=fixture/"save/cache"/CACHE
    cache.mkdir(parents=True,exist_ok=True)
    if any(cache.iterdir()):
        raise FileExistsError(f"cache già popolata: {cache}")
    entries={}
    for relative,data in records():
        p=fixture/relative
        p.parent.mkdir(parents=True,exist_ok=True)
        with p.open("xb") as f: f.write(data)
        entries[relative.as_posix()]={"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest()}
    with (fixture/"synthetic_title_cache.id").open("xb") as f: f.write(MARKER)
    with (base/"synthetic_title_cache_manifest.json").open("x",encoding="utf-8") as f:
        json.dump({"schema":1,"synthetic":True,"tables":9,"paths_per_table":1,
                   "files":entries,"expected_markers":[f"JSRF_CACHE_COMPLETE{i:02}.CMP" for i in range(9)]+["JSRF_CACHE_COMPLETE.CMP"]},f,indent=2,sort_keys=True)
        f.write("\n")
    print("JET2_TITLE_CACHE_FIXTURE: nine bounded LE tables, nine distinct payloads, cold cache")

def verify(fixture):
    # Da invocare soltanto dopo esecuzione su target e raccolta dello Z: reale.
    if (fixture/"synthetic_title_cache.id").read_bytes()!=MARKER:
        raise ValueError("fixture marker")
    cache=fixture/"save/cache"
    for relative,data in records():
        if (fixture/relative).read_bytes()!=data or (cache/relative).read_bytes()!=data:
            raise ValueError(f"source/cache payload differs: {relative}")
        if (cache/relative.parent/(relative.name+"~")).exists():
            raise ValueError(f"unfinished cache write: {relative}")
    for name in [f"JSRF_CACHE_COMPLETE{i:02}.CMP" for i in range(9)]+["JSRF_CACHE_COMPLETE.CMP"]:
        p=cache/CACHE/name
        if not p.is_file() or p.stat().st_size!=0:
            raise ValueError(f"missing or nonempty original marker: {name}")
    print("JET2_TITLE_CACHE_OUTPUT PASS: 18 exact copies, ten native CMP, no temporary files")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    group=p.add_mutually_exclusive_group(required=True)
    group.add_argument("--out",type=Path)
    group.add_argument("--verify",type=Path,help="fixture directory with collected native Z: cache")
    a=p.parse_args()
    if a.out: generate(a.out.resolve())
    else: verify(a.verify.resolve())
