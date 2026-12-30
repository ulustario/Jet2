"""Trasformazioni BE del target PPC32: nessun allargamento di pointer desktop.
Applicare a ogni sorgente PRIMA di compilare, dopo overlay nativo.
Il file x64/wide.py rimane la sorgente condivisa dei call site sized.
"""
from functools import lru_cache
from pathlib import Path
import runpy

@lru_cache(maxsize=4)
def _wide(repo: str):
    return runpy.run_path(str(Path(repo) / "x64" / "wide.py"))["WIDE"]

def _replace(data: bytes, old: str, new: str, rel: str) -> bytes:
    a, b = old.encode("utf-8"), new.encode("utf-8")
    n=data.count(a)
    if n!=1:
        raise RuntimeError(f"Native32 endian: {rel}: expected one replacement, got {n}: {old[:100]!r}")
    return data.replace(a,b,1)

def apply_native32_endian(rel: str,data: bytes,repo: Path)->bytes:
    rel=rel.replace("\\","/").removeprefix("src/")
    # I file della decompilazione possono avere CRLF: mantenere line endings.
    crlf=b"\r\n" in data
    text=data.replace(b"\r\n",b"\n") if crlf else data
    wide=_wide(str(Path(repo).resolve()))
    selected=[]
    if rel in ("JSRF/Files/FileManager.cpp","JSRF/Files/PlayerFileLoaders.cpp","JSRF/Files/MapStageLoaders.cpp",
               "JSRF/Files/ProgressFileLoaders.cpp","JSRF/Files/FontGarageFiles.cpp","JSRF/Files/LogoFiles.cpp","JSRF/Files/IconAndSprNormLoaders.cpp"):
        selected=[(a,b) for a,b in wide[rel] if "__ORDER_BIG_ENDIAN__" in b]
    elif rel=="JSRF/Core/CTextureSlots.cpp":
        # Il layout TextureRecord raw PPC32 è ancora valido per le vecchie chiamate.
        selected=[(a,b) for a,b in wide[rel] if "bool CTextureSlots::ParseTextureSized" in b]
        selected.insert(0,('#include "CTextureSlots.hpp"','#include "CTextureSlots.hpp"\n#include "../Files/Xbox360PlayerTexture.hpp"'))
    elif rel=="JSRF/Core/CTextureSlots.hpp":
        selected=[(a,b) for a,b in wide[rel] if "bool ParseTextureSized" in b]
    elif rel=="MUSASHI/MGameGL.hpp":
        selected=[(a,b) for a,b in wide[rel] if "conserva dimensions" in b]
    elif rel=="JSRF/Files/MotionFile.hpp":
        selected=[('#include "FileSection.hpp"\n','#include "FileSection.hpp"\n#include "WideFiles.hpp"\n')]
    elif rel=="JSRF/Files/FileTypeReaders.cpp":
        selected=[('readSize = GetFileSize(file, NULL);','readSize = this->fileSize = GetFileSize(file, NULL);')]
    elif rel=="JSRF/Mission/RacePathManager.hpp":
        # In PPC32 si può mantenere StageBin::StageBin originale, che effettua
        # relocation in place sulla nostra copia nativa. Non serve StageBuilt
        # né modificare StageCollisions/OffPtr/StageRails del layout originale.
        selected=[('\tStageBinFile *    fileBuf;           // 0xC48\n',
                   '\tStageBinFile *    fileBuf;           // 0xC48\n\tvoid * ownedStageFile; // copia endian PPC32\n')]
    elif rel=="JSRF/Files/StageBin.cpp":
        selected=[('this->fileBuf = (StageBinFile *)stgBinBuf;',
                   'this->fileBuf = (StageBinFile *)stgBinBuf;\n\tthis->ownedStageFile = NULL;'),
                  ('\tif (this->modelSets != NULL) {\n\t\toperator delete(this->modelSets);\n\t}\n}\n',
                   '\tif (this->modelSets != NULL) {\n\t\toperator delete(this->modelSets);\n\t}\n\toperator delete(this->ownedStageFile);\n}\n')]
    for a,b in selected:
        text=_replace(text,a,b,rel)
    if not selected:
        return data
    return text.replace(b"\n",b"\r\n") if crlf else text
