#!/usr/bin/env python3
"""Materializza il corpo originale Blink per il test host, senza riscriverlo."""
import argparse
from pathlib import Path

def extract(source):
    signature = "void CPlayer::Blink() {"
    if source.count(signature) != 1:
        raise ValueError("unexpected original Blink signature")
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 1
    end = brace + 1
    while depth and end < len(source):
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    if depth or end <= brace+1:
        raise ValueError("unexpected original Blink body")
    return source[start:end]

if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    body=extract(a.source.read_text())
    prefix=("using UINT = unsigned;\n"
            "struct CPlayer { UINT frameCounter=0; UINT partModels[3]{}; void Blink(); };\n")
    a.out.write_text(prefix+body+"\n")
