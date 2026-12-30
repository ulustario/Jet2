#!/usr/bin/env python3
"""Fixture sintetiche originali per il gate CMission setupProgress=2.
Riusa il bootstrap Init: non include titolo, script, musica o asset di JSRF.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_sequence import generate as generate_sequence, section, model, motion, texture
MARKER = b"JET2_MISSION_FIXTURE_V1\n"

def identity():
    return [float(i % 5 == 0) for i in range(16)]

def mission_bin():
    # 0x220 = MissionBin PPC32 serialized LE. Tutte le liste vuote.
    # Un record DAT di geometria tag sintetica; nessuno script viene eseguito.
    out = bytearray(0x220)
    struct.pack_into("<I", out, 0, 1)  # stageId 01, non custom
    struct.pack_into("<I", out, 0x1C, 0)  # single-player mark index
    struct.pack_into("<I", out, 0x20, 0)  # professorKMode valido
    struct.pack_into("<I", out, 0x21C, 1)  # totalTags
    return bytes(out)

def tag_model():
    # FVF 0x1206: XYZW + 2 UV float2, 32 B; una lista triangolo.
    mesh_at, verts_at, idx_at = 0x80, 0xA0, 0x100
    out = bytearray(16 + idx_at + 6)
    out[:16] = struct.pack("<4sIII", b"MDLB", 1, 0, 0)
    struct.pack_into("<I", out, 16, mesh_at)
    struct.pack_into("<4f", out, 16 + 0x10, 0, 0, 0, 2)
    struct.pack_into("<16f", out, 16 + 0x20, *identity())
    struct.pack_into("<8I", out, 16 + mesh_at, verts_at, 3, 0x1206, 32, idx_at, 3, 0, 0)
    for i, (x, y, u, v) in enumerate(((0, 0, 0, 0), (1, 0, 1, 0), (0, 1, 0, 1))):
        struct.pack_into("<8f", out, 16 + verts_at + i*32, x, y, 0, 1, u, v, u, v)
    struct.pack_into("<3H", out, 16 + idx_at, 0, 1, 2)
    return bytes(out)

def mission_dat():
    payload = tag_model()
    record = struct.pack("<iIII16f", 0, 0x50 + len(payload), 0, 0, *identity()) + payload
    # Il sentinel negativo ha un DWORD leggibile; padding rende il file allineato.
    return record + struct.pack("<i", -1)

def stage_bin():
    # StageHeaderDisc 0xA0; collision, rail table e regioni visuali hanno basi proprie.
    # Una regione e due oggetti con modello 0 e 1, due set (stage1 e stage2).
    c, r = 0xA0, 0xC0
    rail_bytes = 4 + 0x400*8
    v = r + rail_bytes
    reg, objects = v+20, v+20+0x154
    out = bytearray(objects+2*0x50)
    def w(at, value): struct.pack_into("<I", out, at, value)
    w(0, c); w(8, r); w(12, rail_bytes); w(16, v); w(24, 2)
    for i in range(33): w(28+4*i, min(i,2))
    # Collision head vuota ma valida, 1024 celle rail vuote.
    w(r, 4)
    w(v,12);w(v+4,20);w(v+8,1)
    w(v+12,objects-v);w(v+16,2)
    # Posizioni/modelli artificiali distinti. Matrici locali identita.
    struct.pack_into("<16f", out, reg, *identity())
    for i in range(2):
        at = objects+i*0x50
        matrix = identity()
        matrix[12] = float(i*2)
        struct.pack_into("<16f", out, at, *matrix)
        w(at+0x40, i);w(at+0x44, 0)
    return bytes(out)

def stage_modelset(i):
    payload = model(1.0+i)
    # kind=1, mode=2 (senza texture stage1), una lista chiavi vuota.
    return struct.pack("<5I", 1, i, len(payload), 2, 0) + payload + struct.pack("<2I", 0, 0)

def stage_extras():
    # 20 gruppi coppie keys/modello, gruppo20 texture; un solo modello e una texture.
    groups = [section([struct.pack("<I",0)]), section([model(0.25)])]
    groups += [None] * 18
    groups += [section([texture(15)])]
    return section(groups, b"MULT")

def mark_pixels(color):
    # BC2/DXT3: alfa esplicita a 4 bit, selettori 0, colore RGB565.
    block = bytes([255] * 8) + struct.pack("<HHI", color, 0, 0)
    return block * (256*256)  # 1024x1024, esattamente 1 MiB

def generate(base):
    generate_sequence(base)
    fixture = base / "fixture"
    files = {
        "synthetic_mission.id": MARKER,
        "Media/Mission/mssn0304.bin": mission_bin(),
        "Media/Mission/mssn0304.dat": mission_dat(),
        "save/cache/Media/Mark/DEFAULT/JSRF_TEXS0.JTX": mark_pixels(0xF800),
        "save/cache/Media/Mark/DEFAULT/JSRF_TEXS1.JTX": mark_pixels(0x07E0),
        "Media/Stage/Stg01_.bin": stage_bin(),
        "Media/Stage/Stg01_t.bin": section([section([motion()])], b"MULT"),
        "Media/Stage/Stg01_t.dat": stage_extras(),
        "Media/Stage/Stg01_00.dat": stage_modelset(0),
        "Media/Stage/Stg01_01.dat": stage_modelset(1),
    }
    for name,payload in files.items():
        path=fixture/name
        path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f: f.write(payload)
    manifest={"schema":1,"synthetic":True,"goal":"real CMission setupProgress=2 only",
              "mission_id":0x30004,"stage_id":1,"tags":1,"stage_modelsets":2,
              "fixed_mark_keys":[0x102,0x103],
              "files":{name:{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
                       for name,payload in files.items()}}
    (base/"synthetic_mission_manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_SYNTHETIC_MISSION_FIXTURE",sum(map(len,files.values())))
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
if __name__=="__main__":
    main()
