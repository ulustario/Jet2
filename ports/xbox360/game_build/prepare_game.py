#!/usr/bin/env python3
"""Inventario riproducibile dei sorgenti reali Jet2 per Xbox 360 (nessuna build desktop)."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re

UNITS = ("JSRF/", "MUSASHI/", "CRI/", "XDK/Uuid/")
LEGACY_DECLARATIONS = ("xtl_d3d8.h", "xtl_dsound.h", "xgraphics.h")
SUFFIXES = {".c", ".cpp", ".h", ".hpp", ".inl", ".inc", ".asm"}
# Lista positiva: solo queste unità sono ammesse al primo target.
CORE = ("JSRF/Core/FRNG.cpp", "JSRF/Mission/KeyNames.cpp",
        "JSRF/Hud/HudLayout.cpp", "JSRF/Sound/CharacterSoundTables.cpp",
        "JSRF/Stage/GraphSearch.cpp",
        "JSRF/Stage/CSysBoxRegionManager.cpp",
        "JSRF/Stage/CSysChallengeRegionManager.cpp",
        "JSRF/Stage/CSysRouteSectionManager.cpp",
        "JSRF/Stage/ExitNameRegionManager.cpp",
        "JSRF/Stage/PlaneRegionManager.cpp",
        "JSRF/Hud/ScoreLabels.cpp",
        "JSRF/Files/CFileLoader.cpp",
        "JSRF/Files/ProgressFileLoaders.cpp",
        "JSRF/Core/AnimationMachine.cpp",
        "JSRF/Mission/MissionMap.cpp",
        "JSRF/Mission/MissionPlayerState.cpp",
        "JSRF/Mission/RacePathManager.cpp",
        "JSRF/Player/PlayerParams.cpp")
# Candidati del prossimo gruppo: ciascuno viene compilato indipendentemente da audit_batch.py.
BATCH = (
    "JSRF/Stage/CSysBoxRegionManager.cpp",
    "JSRF/Stage/CSysChallengeRegionManager.cpp",
    "JSRF/Stage/CSysRouteSectionManager.cpp",
    "JSRF/Stage/ExitNameRegionManager.cpp",
    "JSRF/Stage/PlaneRegionManager.cpp",
    "JSRF/Files/CFileLoader.cpp",
    "JSRF/Files/FileTypeReaders.cpp",
    "JSRF/Files/ProgressFileLoaders.cpp",
    "JSRF/Files/SaveData.cpp",
    "JSRF/Core/CLastStage.cpp",
    "JSRF/Core/GameHelpers.cpp",
    "JSRF/Core/AnimationMachine.cpp",
    "JSRF/Core/KeyframeAnimation.cpp",
    "JSRF/Mission/MissionClock.cpp",
    "JSRF/Mission/MissionMachine.cpp",
    "JSRF/Mission/MissionMap.cpp",
    "JSRF/Mission/MissionPlayerState.cpp",
    "JSRF/Mission/RacePathManager.cpp",
    "JSRF/Mission/NoiseTankGroup.cpp",
    "JSRF/Hud/ScoreLabels.cpp",
    "JSRF/Hud/TrickName.cpp",
    "JSRF/Player/PlayerParams.cpp",
    "JSRF/Player/HalfpipeSkateState.cpp",
    "MUSASHI/InputStateTables.cpp",
    "MUSASHI/MatrixAngles.cpp",
)
PATTERNS = {
    "x86": r"(?i)\b(?:__asm|_asm|__m128\w*|_mm_\w+|__rdtsc)\b",
    "msvc": r"\b(?:__fastcall|__stdcall|__declspec|__ptr32|__int64)\b",
    "host-api": r"(?i)\b(?:SDL_\w+|Vk\w+|Windows\.h|D3D\w+|DirectSound\w+)\b",
    "desktop-pointer-shim": r"\b(?:P32P|PPCAST|OUTP|P32_SIZE|INLINE_EMITTED)\b",
}

def inventory(repo):
    original = repo / "Jet2Decomp" / "src"
    overlay = repo / "src"
    if not (original / "JSRF" / "Core" / "FRNG.cpp").is_file() or not overlay.is_dir():
        raise ValueError("Inizializzare Jet2Decomp e utilizzare la radice Jet2")
    records, sources = {}, {}
    for origin, base in (("submodule", original), ("overlay", overlay)):
        for path in sorted(base.rglob("*")):
            if path.is_symlink() or not path.is_file() or path.suffix not in SUFFIXES:
                continue
            rel = path.relative_to(base).as_posix()
            data = path.read_bytes()
            # L'overlay moderno ha precedenza come nel build desktop; nessun widening x64.
            tags = sorted(key for key, pattern in PATTERNS.items()
                          if re.search(pattern, data.decode("latin1")))
            unit = path.suffix in (".c", ".cpp") and rel.startswith(UNITS)
            role = "core" if rel in CORE else "batch-audit" if rel in BATCH else "audit-unit" if unit else "support"
            if origin == "overlay":
                tags.append("desktop-overlay")
            records[rel] = dict(path=rel, role=role, origin=origin, tags=tags,
                                sha256=hashlib.sha256(data).hexdigest(),
                                replaces_original=rel in records)
            sources[rel] = data
    for rel in set(CORE + BATCH):
        if rel not in records or (rel in CORE and records[rel]["origin"] != "submodule"):
            raise ValueError("Unità selezionata assente o sostituita: riesaminare " + rel)
    result = {"schema": 3, "legacy_headers": {name: hashlib.sha256((repo / "x64/include" / name).read_bytes()).hexdigest() for name in LEGACY_DECLARATIONS}, "profile": "native32-candidate",
              "candidate_batch": list(BATCH), "files": [records[k] for k in sorted(records)]}
    result["counts"] = dict(sorted(Counter(r["role"] for r in records.values()).items()))
    return result, sources

def serialize(manifest):
    return json.dumps(manifest, indent=2, sort_keys=True) + "\n"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[3])
    output = parser.add_mutually_exclusive_group(required=True)
    output.add_argument("--output", type=Path, help="Nuova cartella, esterna ai sorgenti")
    output.add_argument("--manifest-only", action="store_true")
    args = parser.parse_args()
    repo = args.repo.resolve()
    manifest, sources = inventory(repo)
    if args.manifest_only:
        print(serialize(manifest), end="")
        return
    dst = args.output.resolve()
    # Nessuna cancellazione; evitare ogni scrittura su una sorgente o checkout.
    forbidden = [repo / "src", repo / "Jet2Decomp", repo / "host", repo / "x64", repo / ".git"]
    if dst == repo or dst in repo.parents or any(dst == p or p in dst.parents for p in forbidden):
        raise ValueError("Destinazione non consentita")
    dst.mkdir(parents=True, exist_ok=False)
    for rel, data in sources.items():
        p = dst / "src" / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
    legacy = dst / "compat/jet2_legacy"
    legacy.mkdir(parents=True)
    for name in LEGACY_DECLARATIONS:
        data = (repo / "x64/include" / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != manifest["legacy_headers"][name]:
            raise ValueError("Dichiarazioni legacy modificate durante preparazione")
        (legacy / name).write_bytes(data)
    (dst / "manifest.json").write_text(serialize(manifest), encoding="utf-8")
    # La lista CMake viene derivata dallo stesso inventario: niente doppia allowlist.
    core = [r["path"] for r in manifest["files"] if r["role"] == "core"]
    (dst / "core_sources.cmake").write_text(
        "set(JET2_CORE_SOURCES\n" + "".join('  "${SOURCE}/' + p + '"\n' for p in core) + ")\n", encoding="utf-8")
    print(manifest["counts"])

if __name__ == "__main__":
    main()
