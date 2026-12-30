#!/usr/bin/env python3
"""Inventario locale di possibili contenitori video; nessun upload/decoding."""
import argparse
import json
import os
from pathlib import Path

VIDEO_SUFFIXES = {".asf", ".wmv", ".xmv", ".bik", ".bk2", ".avi", ".mpg",
                  ".mpeg", ".m2v", ".mp4", ".mov", ".mkv", ".webm", ".smk"}
ASF_GUID = bytes.fromhex("3026b2758e66cf11a6d900aa0062ce6c")

def identify(header):
    if header.startswith(ASF_GUID):
        return "ASF (codec da verificare)"
    if header[:4] == b"RIFF" and header[8:12] == b"AVI ":
        return "RIFF AVI"
    if header[:4] in (b"BIKi", b"BIKb", b"BIKf", b"BIKg", b"KB2a", b"KB2b"):
        return "Bink (versione da verificare)"
    if header[:4] in (b"SMK2", b"SMK4"):
        return "Smacker"
    if header[:4] == b"\x00\x00\x01\xba":
        return "MPEG-PS"
    if header[4:8] == b"ftyp":
        return "ISO-BMFF"
    if header.startswith(b"\x1a\x45\xdf\xa3"):
        return "EBML (Matroska/WebM da verificare)"
    return None

def audit(root):
    root = root.resolve(strict=True)
    if not root.is_dir():
        raise ValueError("Indicare la cartella Media estratta dalla propria copia")
    result = {"files_checked": 0, "candidates": [], "errors": []}
    for directory, dirs, names in os.walk(root, followlinks=False):
        base = Path(directory)
        dirs[:] = [d for d in dirs if not (base / d).is_symlink()]
        for name in sorted(names):
            p = base / name
            if p.is_symlink() or not p.is_file():
                continue
            relative = p.relative_to(root).as_posix()
            try:
                # Leggi al massimo 16 byte anche per file senza estensione
                # video, per riconoscere un contenitore con nome non standard.
                with p.open("rb") as f:
                    header = f.read(16)
                size = p.stat().st_size
                result["files_checked"] += 1
                kind = identify(header)
                if kind or p.suffix.lower() in VIDEO_SUFFIXES:
                    result["candidates"].append({"path": relative, "bytes": size,
                        "container_hint": kind or "estensione soltanto; non validato"})
            except OSError as exc:
                result["errors"].append({"path": relative, "error": exc.__class__.__name__})
    result["candidates"].sort(key=lambda row: row["path"])
    return result

def self_test():
    assert identify(ASF_GUID) == "ASF (codec da verificare)"
    assert identify(ASF_GUID[:8]) is None
    assert identify(b"RIFFxxxxAVI ") == "RIFF AVI"
    assert identify(b"RIFFxxxxWAVE") is None
    assert identify(b"\0\0\0\x18ftypisom") == "ISO-BMFF"
    assert identify(b"\0"*16) is None
    assert identify(b"SMK2") == "Smacker"
    assert identify(b"BIKi") == "Bink (versione da verificare)"
    print("JET2_MEDIA_MOVIE_SIGNATURE_PASS")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("media", nargs="?", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
    elif args.media is None:
        parser.error("specificare Media oppure --self-test")
    else:
        print(json.dumps(audit(args.media), ensure_ascii=False, indent=2))

if __name__ == "__main__":
    main()
