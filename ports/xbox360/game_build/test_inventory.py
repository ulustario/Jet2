#!/usr/bin/env python3
"""Verifica dell'inventario sul checkout reale, senza scritture."""
import hashlib
from pathlib import Path
import argparse
from prepare_game import CORE, inventory, serialize

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("repo", nargs="?", type=Path, default=Path(__file__).resolve().parents[3])
parser.add_argument("--native-endian", action="store_true")
parser.add_argument("--native-renderer", action="store_true")
args=parser.parse_args()
repo=args.repo.resolve()
native_endian=args.native_endian
native_renderer=args.native_renderer
manifest, sources = inventory(repo, native_endian,native_renderer)
second, _ = inventory(repo, native_endian,native_renderer)
assert serialize(manifest) == serialize(second)
assert manifest["counts"]["core"] == len(CORE)
assert len(manifest["files"]) == len(sources)
assert [r["path"] for r in manifest["files"]] == sorted(sources)
for record in manifest["files"]:
    rel = record["path"]
    if record["origin"] == "generated-alias":
        assert record["input_sha256"] is None and hashlib.sha256(sources[rel]).hexdigest() == record["sha256"]
        continue
    base = repo / ("src" if record["origin"] == "overlay" else "Jet2Decomp/src")
    raw = (base / rel).read_bytes()
    assert hashlib.sha256(raw).hexdigest() == record["input_sha256"]
    assert record["patched"] == (sources[rel] != raw)
    if not record["patched"]:
        assert sources[rel] == raw
    assert hashlib.sha256(sources[rel]).hexdigest() == record["sha256"]
    if rel in CORE:
        assert record["role"] == "core" and record["origin"] == "submodule"
    if record["origin"] == "submodule":
        assert (not (repo / "src" / rel).is_file()) or record["reverted_overlay"]
# Batch 24: i caller sono in altre TU; il provider definisce metodi esterni.
player=sources["JSRF/Player/PlayerHelpers.cpp"].decode("latin1")
for signature in (
    "int CPlayer::Pitch(", "int CPlayer::Roll(", "int CPlayer::Yaw(",
    "int CPlayer::Elevation(", "BOOL CPlayer::IsInPlay()",
    "float CPlayer::StickMagnitude()", "UINT CPlayer::StickAngle()",
    "UINT CPlayer::GetButtons()", "int CPlayer::CountHolders()",
):
    assert player.count(signature) == 1 and "inline "+signature not in player
# Il player originale non usa lo stato PlayerTick del port desktop.
player_sound="JSRF/Sound/PlayerSounds.cpp"
assert sources[player_sound] == (repo/"Jet2Decomp/src"/player_sound).read_bytes()
assert b"g_playerStep" not in sources[player_sound] and b"g_playerFrame" not in sources[player_sound]
for name, digest in manifest["legacy_headers"].items():
    assert hashlib.sha256((repo / "x64/include" / name).read_bytes()).hexdigest() == digest
print("JET2_SOURCE_INVENTORY PASS", manifest["counts"])
