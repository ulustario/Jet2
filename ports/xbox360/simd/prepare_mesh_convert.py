#!/usr/bin/env python3
"""Stage del percorso CPU completo di conversione FVF + skinning."""
import argparse
from pathlib import Path
from prepare_math import ROOT
from prepare_mesh_math import stage_mesh
from native32_math import apply_unit_fixups
import build

NAMES={"TexCoordSize","Native32MeshWords","Native32MeshSpan","Native32MissingTexCoords",
       "WriteOutlineVertices","KnownSets","CheckLayout","CheckMeshLayout","TexCoordFloatCount",
       "CopyRepeatedFloats","ConvertMeshVertices"}
def stage_conversion(out):
    stage_mesh(out)
    # Le unità grafiche intere dipendono da COM. Il gate estrae soltanto
    # i corpi CPU reali dal sorgente staged, mantenendo correzioni identiche
    # a prepare_game.py. Non ricostruisce gli algoritmi.
    rel="MUSASHI/MeshLists.cpp"
    src=apply_unit_fixups(rel,(ROOT/"Jet2Decomp/src"/rel).read_bytes(),
                          build.replace_asm_functions, build.functions).decode("latin-1")
    funcs=[(name,src[a:b]) for name,a,b in build.functions(src) if name in NAMES]
    if len(funcs)!=len(NAMES) or {n for n,_ in funcs}!=NAMES:
        raise RuntimeError("funzioni conversione mancanti o duplicate")
    (out/"MeshConvertCpu.cpp").write_text('#include "MeshConversionFixture.hpp"\n'+"\n\n".join(b for _,b in funcs)+"\n",encoding="latin-1")
    (out/"MeshDescription.hpp").write_bytes((ROOT/"Jet2Decomp/src/MUSASHI/MeshDescription.hpp").read_bytes())
    # Firme estratte dal vero DrawObjects.hpp, nessuna duplicazione logica.
    header=(ROOT/"Jet2Decomp/src/MUSASHI/DrawObjects.hpp").read_text(encoding="latin-1")
    import re
    decl=[]
    for name in ("WriteOutlineVertices","ConvertMeshVertices"):
        found=re.findall(r"^HRESULT\s+[^;\n]*\b"+name+r"\([^;\n]*\);",header,re.M)
        if len(found)!=1: raise RuntimeError("firma "+name)
        decl.extend(found)
    fixture="""#pragma once
#include <xtl.h>
#include "MeshDescription.hpp"
struct CBufferEntryList;
struct FixtureVertexLighting {
    UINT calls;
    DWORD lastDiffuse,lastSpecular;
    void ComputeVertexLighting(DWORD* output,float*,float*,const DWORD* input);
};
extern FixtureVertexLighting* g_drawGraphics;
"""
    (out/"MeshConversionFixture.hpp").write_text(fixture+"\n".join(decl)+"\n",encoding="latin-1")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    stage_conversion(p.parse_args().out)
