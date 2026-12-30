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

def one(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"modello sorgente cambiato: {old!r}")
    return text.replace(old, new, 1)

def stage(out):
    base = ROOT / "Jet2Decomp/src/MUSASHI"
    units = {}
    for name in ("MMath", "MMatrix", "CollisionPlane"):
        src = (base / (name + ".cpp")).read_text(encoding="latin-1")
        if name != "MMatrix":
            src = build.replace_asm_functions("MUSASHI/" + name + ".cpp", src)
        if name == "MMath":
            # Le funzioni fold duplicano il layout binario x86, non partecipano
            # alla logica del gioco e non possono appartenere al target PPC.
            src = one(src, '#include "fold_MMath.h"', '// fold x86 escluso per PPC')
        src = re.sub(r"__declspec\(align\((\d+)\)\)", r"__attribute__((aligned(\1)))", src)
        # I commenti originali citano __asm, non contano come corpi assembly.
        if any("__asm" in src[a:b] for _, a, b in build.functions(src)):
            raise RuntimeError(f"assembly residuo nella unità {name}")
        units[name + ".cpp"] = src
        header = (base / (name + ".hpp")).read_text(encoding="latin-1")
        if name == "MMatrix":
            # La versione è una parola NATIVA 0x00000200. La struttura
            # sovrapposta deve leggere major=2/minor=0 anche in big endian.
            header = one(header, "\t\t\tchar unused;\n\t\t\tchar m_cVersionMajor;\n\t\t\tWORD m_wVersionMinor;",
                """#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            WORD m_wVersionMinor;
            char m_cVersionMajor;
            char unused;
#else
            char unused;
            char m_cVersionMajor;
            WORD m_wVersionMinor;
#endif""")
        if name == "CollisionPlane":
            # L'overlay accede a float* mentre l'header decompilato usa void*.
            # Su PPC conserva size originale 0x30, come sul desktop wide.
            header = one(header, "\tvoid *    cornerB;      // second and third point (MakeTriangle)\n\tvoid *    cornerC;\n\tDWORD     pad_0x28[2];",
                """    float * cornerB;
    float * cornerC;
#if __SIZEOF_POINTER__ == 4
    DWORD pad_0x28[2];
#endif""")
        units[name + ".hpp"] = header
    # Usare anche le due unità C++ matrice della versione port, senza copie
    # permanenti nel repository; gli header staged garantiscono stesso ABI.
    for name in ("MatrixStack.cpp", "MatrixQuaternions.cpp"):
        units[name] = (ROOT / "src/MUSASHI" / name).read_text(encoding="latin-1")
    out.mkdir(parents=True, exist_ok=True)
    for name, text in units.items():
        (out / name).write_text(text, encoding="latin-1")
    return units

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", required=True, type=Path)
    stage(p.parse_args().out)
