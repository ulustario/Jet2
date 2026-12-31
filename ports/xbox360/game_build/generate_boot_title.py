#!/usr/bin/env python3
"""Genera fixture del titolo artificiale: solo forme, nessun asset del gioco."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_sequence import generate as generate_sequence, section, model, motion, texture
MARKER = b"JET2_TITLE_FIXTURE_V1\n"

def title_dat():
    # I sette slot sono distinti; CTitleScreen usa direttamente 0..6.
    return section([section([texture(8)]), section([model(1.0+i*0.125) for i in range(7)])], b"MULT")

def title_bin():
    # Ogni modello ha uno slot partTextures, anche se il puntatore e' nullo.
    # Il triangolo animato (slot 3) ha un solo osso e motion[0] a due frame.
    return section([section([None]*7), section([motion()])], b"MULT")

def demo():
    # Header e descrittore 0x18+0x1c; PlayerStart 0x34; un run 8 byte;
    # CDemoCamera 0x30, statica (mode=4), posizione e target indipendenti.
    player, stream, camera = 52, 104, 112
    out = bytearray(camera+48)
    struct.pack_into("<II4i", out, 0, 1, 0x5A, 1, 0, 0, 0)
    struct.pack_into("<7I", out, 24, 60, player, 0, 0, 0, camera, 1)
    struct.pack_into("<II4f3i4I", out, player, 1, 0, 0., 1., 0., -1.,
                     0, 0, 0, 0, 0, 52, 0)
    struct.pack_into("<4H", out, stream, 0x8000|60, 0, 0, 0)
    struct.pack_into("<4I6f2i", out, camera, 60, 0, 4, 0,
                     0., 3., -6., 0., 0., 0., 0x2000, 0)
    return bytes(out)

def generate(base):
    generate_sequence(base, startup=True)
    fixture = base / "fixture"
    files = {"synthetic_title.id": MARKER, "Media/Title/playdemo00.dat": demo()}
    for name in ("Title", "TitleE", "TitleF", "TitleG", "TitleS"):
        files[f"Media/Title/{name}.dat"] = title_dat()
        files[f"Media/Title/{name}.bin"] = title_bin()
    for name, payload in files.items():
        path = fixture / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as f: f.write(payload)
    manifest = {"schema": 1, "synthetic": True,
                "goal": "CFileLoader index0 real title DAT/BIN/demo registration only",
                "models": 7, "motion_frames": 2, "texture_key": 0xD1000009,
                "demo_mission": 0x5A, "demo_frames": 60,
                "files": {name: {"bytes": len(payload), "sha256": hashlib.sha256(payload).hexdigest()}
                          for name, payload in files.items()}}
    with (base / "synthetic_title_manifest.json").open("x", encoding="utf-8") as f:
        f.write(json.dumps(manifest, indent=2, sort_keys=True)+"\n")
    print("JET2_SYNTHETIC_TITLE_FIXTURE", sum(map(len, files.values())))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True, type=Path)
    generate(parser.parse_args().out.resolve())
if __name__ == "__main__":
    main()
