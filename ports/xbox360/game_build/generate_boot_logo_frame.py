#!/usr/bin/env python3
"""Crea fixture della prima schermata originale, senza immagini o musica commerciali."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_sequence import section, texture
from generate_boot_title import generate as generate_title

def plain(i, color):
    # Stessa intestazione BC1 del loader originale, blocco di colore pieno.
    h = bytearray(texture(i)[:32])
    return bytes(h) + struct.pack("<HHI", color, 0, 0)

def generate(base, *, full_cache=False):
    # Il generatore Title rifiuta input non vuoto prima di qualsiasi modifica.
    if full_cache:
        from generate_boot_title_cache import generate as generate_cache
        generate_cache(base)
    else:
        generate_title(base)
    fixture = base / "fixture"
    old = section([texture(6), texture(7)])
    new = section([plain(6, 0xF800), plain(7, 0x001F)])
    files = {}
    for language in "JEFGSI":
        name = f"Media/Title/Logo{language}.dat"
        p = fixture / name
        if p.read_bytes() != old:
            raise ValueError(f"Fixture logo inattesa: {name}")
        p.write_bytes(new)
        files[name] = dict(bytes=len(new), sha256=hashlib.sha256(new).hexdigest())
    # I manifest del generatore Title/Sequence non descrivono più i logo:
    # aggiornare i soli hash di quei file per non conservare dati divergenti.
    for p in base.glob("*manifest.json"):
        manifest=json.loads(p.read_text(encoding="utf-8"))
        entries=manifest.get("files", {})
        for name,value in files.items():
            if name in entries: entries[name]=value
        p.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n", encoding="utf-8")
    (fixture/"synthetic_logo_frame.id").write_bytes(b"JET2_LOGO_FRAME_FIXTURE_V1\n")
    with (base/"synthetic_logo_frame_manifest.json").open("x", encoding="utf-8") as f:
        json.dump({"schema":1,"synthetic":True,"files":files,
                   "goal":"RunFrame -> first logo fade and sustained state, no full title/gameplay"},f,indent=2,sort_keys=True)
        f.write("\n")
    print("JET2_LOGO_FRAME_FIXTURE: all six logo variants artificial red/blue BC1")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    p.add_argument("--full-cache", action="store_true", help="use all twelve preload groups and cold cache tables")
    a=p.parse_args()
    generate(a.out.resolve(),full_cache=a.full_cache)
