#!/usr/bin/env python3
"""Genera unità MUSASHI native per il test Xbox 360, senza duplicare gli overlay."""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT))
sys.dont_write_bytecode = True
import build  # Il parser/sostituzioni originali di Jet2 sono la fonte unica.
sys.path.insert(0, str(ROOT / 'ports/xbox360/game_build'))
from native32_math import apply_header_fixups, apply_unit_fixups

def stage(out):
    base = ROOT / "Jet2Decomp/src/MUSASHI"
    units = {}
    for name in ("MMath", "MMatrix", "CollisionPlane"):
        src = base / (name + ".cpp")
        units[src.name] = apply_unit_fixups("MUSASHI/" + src.name, src.read_bytes(),
                                           build.replace_asm_functions, build.functions)
        header = base / (name + ".hpp")
        units[header.name] = apply_header_fixups("MUSASHI/" + header.name, header.read_bytes())
    # Anche le due unità C++ matrice usano gli header staged.
    for name in ("MatrixStack.cpp", "MatrixQuaternions.cpp"):
        units[name] = (ROOT / "src/MUSASHI" / name).read_bytes()
    out.mkdir(parents=True, exist_ok=True)
    for name, data in units.items():
        (out / name).write_bytes(data)
    return units

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", required=True, type=Path)
    stage(p.parse_args().out)
