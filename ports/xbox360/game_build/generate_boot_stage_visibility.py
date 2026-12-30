#!/usr/bin/env python3
"""Genera una variante isolata della fixture missione con regione realmente visibile."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_mission import generate as generate_mission, stage_bin

MARKER = b"JET2_STAGE_VISIBILITY_FIXTURE_V1\n"

def volume(extent):
    # IsInVolume legge sei punti seguiti dalle sei normali uscenti.
    normals = [(1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)]
    points = [tuple(extent*x for x in normal) for normal in normals]
    return struct.pack("<36f", *(x for point in points+normals for x in point))

def visible_stage_bin():
    out = bytearray(stage_bin())
    visual = struct.unpack_from("<I", out, 16)[0]
    region = visual + struct.unpack_from("<I", out, visual+4)[0]
    assert struct.unpack_from("<I", out, visual+8)[0] == 1
    assert len(out) % 4 == 0
    out[region:region+0x90] = volume(10)
    # Offsets delle regioni relative al blocco visuals, non al file.
    sub = len(out) - visual
    out.extend(volume(5))
    visible = len(out) - visual
    out.extend(struct.pack("<I",0))
    struct.pack_into("<4I", out, region+0x90, sub, 1, visible, 1)
    return bytes(out)

def generate(base):
    # Il generatore base rifiuta output preesistenti. Si modifica soltanto
    # la copia appena generata e verificata, mai un dato utente.
    generate_mission(base)
    fixture = base / "fixture"
    path = fixture / "Media/Stage/Stg01_.bin"
    if path.read_bytes() != stage_bin():
        raise ValueError("unexpected freshly generated stage fixture")
    data = visible_stage_bin()
    path.write_bytes(data)
    marker = fixture / "synthetic_stage_visibility.id"
    with marker.open("xb") as f:
        f.write(MARKER)
    manifest_path = base / "synthetic_mission_manifest.json"
    manifest = json.loads(manifest_path.read_text())
    manifest["goal"] = "synthetic stage visibility after real CMission setupProgress=3 (no player/draw)"
    manifest["visible_region"] = {"outer_extent":10,"inner_extent":5,"visible":[0]}
    for name,payload in [("Media/Stage/Stg01_.bin",data),("synthetic_stage_visibility.id",MARKER)]:
        manifest["files"][name] = {"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
    manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_STAGE_VISIBILITY_FIXTURE",len(data))

if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
