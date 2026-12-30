#!/usr/bin/env python3
"""Genera esclusivamente fixture sintetiche di avvio di ActSequence."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_font import font, prepare_output_dir

MARKER = b"JET2_SEQUENCE_FIXTURE_V1\n"

def section(records, magic=b"NORM"):
    """FileSection: tabella dei descrittori e payload distinti, offset LE."""
    count = len(records)
    out = bytearray(struct.pack("<4sIII", magic, count, 0, 0) + bytes(count * 16))
    for i, record in enumerate(records):
        at = 16 + i * 16
        nxt = at + 16 if i + 1 < count else 0
        if not record:
            struct.pack_into("<IIII", out, at, 0, nxt, 0, 0)
            continue
        while len(out) % 4:
            out.append(0)
        struct.pack_into("<IIII", out, at, len(out), nxt, len(record), 0)
        out.extend(record)
    return bytes(out)

def model(scale):
    # Un triangolo indipendente dal gioco, un nodo rigido, niente texture.
    # Mesh flags 0x112 = XYZ + normale + UV, 8 float per vertice.
    node_bytes, mesh_bytes, vertex_bytes = 128, 32, 3 * 32
    vert = node_bytes + mesh_bytes
    index = vert + vertex_bytes
    data = bytearray(16 + index + 6)
    data[:16] = struct.pack("<4sIII", b"MDLB", 1, 0, 0)
    struct.pack_into("<I", data, 16, node_bytes)
    struct.pack_into("<4f", data, 16 + 0x10, 0, 0, 0, scale * 2)
    struct.pack_into("<16f", data, 16 + 0x20, *[float(i % 5 == 0) for i in range(16)])
    struct.pack_into("<8I", data, 16 + node_bytes, vert, 3, 0x112, 32, index, 3, 0, 0)
    for i, (x, y, u, v) in enumerate(((0, 0, 0, 0), (scale, 0, 1, 0), (0, scale, 0, 1))):
        struct.pack_into("<8f", data, 16 + vert + i * 32, x, y, 0, 0, 0, 1, u, v)
    struct.pack_into("<3H", data, 16 + index, 0, 1, 2)
    return bytes(data)

def motion():
    # Due frame di sola traslazione, un osso, key arrays validi.
    return struct.pack("<BBHI4I6f", 1, 1, 2, 8, 1, 24, 0, 0, 0, 0, 0, 0.125, 0, 0)

def texture(i):
    # Blocchi BC1 4x4 con key separate; nessun glifo o texture commerciale.
    header = bytearray(32)
    struct.pack_into("<I", header, 0, 0xD1000001 + i)
    struct.pack_into("<H", header, 0x14, 4)
    struct.pack_into("<I", header, 0x18, 0x101)
    block = struct.pack("<HHI", 0xF800 | (i << 5), 0x07E0, (0x01234567 * (i+1)) & 0xFFFFFFFF)
    return bytes(header) + block

def pcm_silence():
    # Un breve segnale di prova PCM16 mono; non musica né effetti del gioco.
    raw = bytes(128 * 2)
    return (struct.pack("<4sI4s4sIHHIIHH4sI", b"RIFF", 36+len(raw), b"WAVE", b"fmt ", 16,
                        1, 1, 22050, 44100, 2, 16, b"data", len(raw)) + raw)

def bank():
    # Il bank SE ha descrittori inline, non la tabella FileSection usata dal font.
    # Tutti i 16 indici del vero bank SYS esistono; solo silenzio.
    out = bytearray(struct.pack("<4sIII", b"NORM", 16, 0, 0))
    payload = pcm_silence()
    for i in range(16):
        at = len(out)
        after = at + 16 + len(payload)
        out.extend(struct.pack("<IIII", at + 16, after if i < 15 else 0, len(payload), 0))
        out.extend(payload)
    return bytes(out)

def generate(base, *, startup=False):
    # Mai sovrascrivere una directory preesistente o una copia del gioco.
    prepare_output_dir(base)
    fixture = base / "fixture"
    files = {
        "synthetic_sequence.id": MARKER,
        "Media/Font/TNRoman.bin": font(),
        "Media/Progress/Progress.dat": section([model(1.0), model(0.5), None, motion()]),
        "Media/Font/jetfont.dat": section([texture(i) for i in range(6)]),
        "Media/Sounds/SE/se_sys.dat": bank(),
    }
    if startup:
        # Motivi BC1 di prova per gli stessi due slot in tutte le lingue.
        # La missione condivide i dati di Init, ma non questo passaggio.
        files["synthetic_sequence.id"] = b"JET2_SEQUENCE_FIXTURE_V2\n"
        for language in "JEFGSI":
            files[f"Media/Title/Logo{language}.dat"] = section([texture(6), texture(7)])
    for name, payload in files.items():
        path = fixture / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as f: f.write(payload)
    manifest = {"schema": 1, "synthetic": True,
                "goal": "CActSequence Init -> StartBuildCache; no title/draw",
                "models": 2, "motion_frames": 2, "font_textures": 6, "bank8_pcm_entries": 16,
                "files": {name: {"bytes": len(payload), "sha256": hashlib.sha256(payload).hexdigest()}
                          for name, payload in files.items()}}
    if startup:
        manifest.update(schema=2, goal="Init -> StartBuildCache -> WaitDestructLogos", startup_textures=2)
    with (base / "synthetic_sequence_manifest.json").open("x", encoding="utf-8") as f:
        f.write(json.dumps(manifest, indent=2, sort_keys=True) + "\n")
    print("JET2_SYNTHETIC_SEQUENCE_FIXTURE", sum(len(x) for x in files.values()))

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True, type=Path)
    generate(parser.parse_args().out.resolve(), startup=True)

if __name__ == "__main__":
    main()
