#!/usr/bin/env python3
"""Verifica dell'inventario sul checkout reale, senza scritture."""
import hashlib
from pathlib import Path
import sys
from prepare_game import CORE, inventory, serialize

repo = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[3]
native_endian = "--native-endian" in sys.argv[2:]
native_renderer = "--native-renderer" in sys.argv[2:]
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
for name, digest in manifest["legacy_headers"].items():
    assert hashlib.sha256((repo / "x64/include" / name).read_bytes()).hexdigest() == digest
print("JET2_SOURCE_INVENTORY PASS", manifest["counts"])
