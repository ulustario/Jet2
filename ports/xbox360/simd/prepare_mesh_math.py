#!/usr/bin/env python3
"""Stage del solo sottoinsieme CPU di MeshLists/SseHelpers (niente renderer mock)."""
import argparse
import re
from pathlib import Path
from prepare_math import ROOT, stage

def stage_mesh(out):
    units=stage(out)
    # I tipi e le firme vengono dalla dichiarazione del motore; la fixture
    # evita gli altri header COM/grafici non usati dalle funzioni CPU.
    header=(ROOT/"Jet2Decomp/src/MUSASHI/DrawObjects.hpp").read_text(encoding="latin-1")
    names=("CopyRows", "WriteWidePointX", "WriteWidePointY", "WriteWidePointAdvanceX",
           "WriteWidePointAdvanceY", "WriteWidePointsX", "WriteWidePointsY",
           "WriteWidePointsAdvanceX", "WriteWidePointsAdvanceY", "WriteWideSegments",
           "WriteWideSegmentsAdvance", "BuildQuadVertices", "SkinVertices", "SkinPositions",
           "TransformVerticesByBone", "TransformPositionsByBone", "InterpolatePositions",
           "InterpolateVertices")
    declaration=re.search(r"^struct QuadDesc \{[\s\S]*?^\};",header,re.M)
    if not declaration:
        raise RuntimeError("QuadDesc assente")
    declarations=["#pragma once", '#include <xtl.h>', '#include "MMatrix.hpp"', declaration.group(0)]
    for name in names:
        where=(ROOT/"Jet2Decomp/src/MUSASHI/QuadDrawing.cpp").read_text(encoding="latin-1") if name=="CopyRows" else header
        found=re.findall(r"^void\s+[^;\n]*\b"+name+r"\([^;\n]*\);",where,re.M)
        if len(found)!=1:
            raise RuntimeError(f"firma {name} assente o ambigua")
        declarations.append(found[0])
    declarations.extend(("extern void* g_currentMatrixSlot;", "extern void* g_sinCosTable;"))
    (out/"MeshCpuFixture.hpp").write_text("\n".join(declarations)+"\n",encoding="latin-1")
    for name,includes in (("MeshLists", '#include "MeshCpuFixture.hpp"'),
                           ("SseHelpers", '#include <xtl.h>\n#include "MMatrix.hpp"\n#include "MMath.hpp"')):
        overlay=ROOT/"x64/MUSASHI"/(name+".cpp")
        (out/(name+"Cpu.cpp")).write_bytes((includes+"\n").encode()+overlay.read_bytes())
    return units

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    stage_mesh(p.parse_args().out)
