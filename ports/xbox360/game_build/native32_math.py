"""Correzioni MUSASHI in staging PPC32. Nessuna modifica alle sorgenti."""
import re
from native32_mesh import apply_mesh_fixups

MATH_UNITS = frozenset(
    "MUSASHI/" + name + ".cpp"
    for name in ("MMath", "MMatrix", "CollisionPlane", "SseHelpers",
                 "MeshLists", "Tangents", "LinearCurve")
)

def one(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"modello sorgente cambiato: {old!r}")
    return text.replace(old, new, 1)

def apply_header_fixups(rel, data):
    """Applica solo correzioni ABI native, non la conversione di file di gioco."""
    if rel not in ("MUSASHI/MMatrix.hpp", "MUSASHI/CollisionPlane.hpp"):
        return data
    text = data.decode("latin-1").replace("\r\n", "\n")
    if rel == "MUSASHI/MMatrix.hpp":
        # Lo stato esporta un DWORD nativo; l'ordine del suo alias struct
        # deve essere coerente con i bit del DWORD, non con i byte del disco.
        text = one(text, "\t\t\tchar unused;\n\t\t\tchar m_cVersionMajor;\n\t\t\tWORD m_wVersionMinor;",
            """#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            WORD m_wVersionMinor;
            char m_cVersionMajor;
            char unused;
#else
            char unused;
            char m_cVersionMajor;
            WORD m_wVersionMinor;
#endif""")
    else:
        text = one(text, "\tvoid *    cornerB;      // second and third point (MakeTriangle)\n\tvoid *    cornerC;\n\tDWORD     pad_0x28[2];",
            """    float * cornerB;
    float * cornerC;
#if __SIZEOF_POINTER__ == 4
    DWORD pad_0x28[2];
#endif""")
    return text.encode("latin-1")

def apply_unit_fixups(rel, data, replace_asm_functions, functions):
    """Usa callback originali build.py, senza importare/modificare wide.py."""
    if rel not in MATH_UNITS:
        return data
    src = data.decode("latin-1").replace("\r\n", "\n")
    src = replace_asm_functions(rel, src)
    if rel == "MUSASHI/MeshLists.cpp":
        # Il sostitutore perde lo static originale; DrawObjects ha un
        # CopyRows pubblico distinto che altrimenti produce doppio simbolo.
        src = one(src, "void __cdecl CopyRows(", "static void __cdecl CopyRows(")
        src = apply_mesh_fixups(src, functions)
    # I fold sono solo filler per layout binario x86.
    src = re.sub(r'^#include "fold_[^"]+"\s*$', '// fold x86 escluso per PPC', src, flags=re.M)
    src = re.sub(r"__declspec\(align\((\d+)\)\)", r"__attribute__((aligned(\1)))", src)
    if any("__asm" in src[a:b] for _, a, b in functions(src)):
        raise RuntimeError(f"assembly residuo nella unità {rel}")
    return src.encode("latin-1")
