#!/usr/bin/env python3
"""Regressione batch25: Ninja crea la directory OUTPUT in anticipo."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root=Path(__file__).resolve().parent
scripts=["generate_boot_font.py","generate_boot_sequence.py"]
# La fixture missione deriva dalla stessa funzione di sequence.
if (root/"generate_boot_mission.py").exists():
    scripts.append("generate_boot_mission.py")
if (root/"generate_boot_stage_visibility.py").exists():
    scripts.append("generate_boot_stage_visibility.py")

if (root/"generate_boot_character_script.py").exists():
    scripts.append("generate_boot_character_script.py")

if (root/"generate_boot_stage_frame.py").exists():
    scripts.append("generate_boot_stage_frame.py")

if (root/"generate_boot_stage_floor.py").exists():
    scripts.append("generate_boot_stage_floor.py")

scripts.append("generate_boot_player_spawn.py")
scripts.append("generate_boot_title.py")
scripts.append("generate_boot_logo_frame.py")
scripts += ["generate_boot_title_preload.py","generate_boot_title_preload_actors.py","generate_boot_title_full_preload.py"]

scripts.append("generate_boot_title_cache.py")
scripts.append("generate_boot_title_demo_entry.py")
scripts.append("generate_boot_title_replay.py")
scripts.append("generate_boot_title_visual.py")
scripts.append("generate_boot_title_menu_input.py")
scripts.append("generate_boot_title_story.py")
scripts.append("generate_boot_title_live_story.py")

def run(script, destination):
    return subprocess.run([sys.executable,"-B",str(root/script),"--out",str(destination)],
                          capture_output=True,text=True,check=False)

def snapshot(path):
    return {str(p.relative_to(path)):hashlib.sha256(p.read_bytes()).hexdigest()
            for p in path.rglob("*") if p.is_file()}

with tempfile.TemporaryDirectory() as work:
    for script in scripts:
        base=Path(work)/script
        base.mkdir()  # come il runner CMake/Ninja
        good=run(script,base)
        assert good.returncode==0,good.stderr
        before=snapshot(base)
        assert before
        if script=="generate_boot_player_spawn.py":
            manifest=json.loads((base/"synthetic_mission_manifest.json").read_text())
            flags=list(range(0x1B0,0x1B8))
            assert manifest["player_spawn"]["flags"]==manifest["character_script"]["mission_flags"]==flags
            assert "synthetic_player_spawn.id" in manifest["files"]
            assert "synthetic_character_script.id" not in manifest["files"]
            assert not (base/"fixture/synthetic_character_script.id").exists()
            for name,entry in manifest["files"].items():
                assert before["fixture/"+name]==entry["sha256"]
                assert (base/"fixture"/name).stat().st_size==entry["bytes"]
        # Anche una fixture già generata non va sovrascritta.
        assert run(script,base).returncode!=0
        assert snapshot(base)==before
        user=Path(work)/(script+"-nonempty")
        user.mkdir()
        (user/"untouched.txt").write_bytes(b"untouched")
        assert run(script,user).returncode!=0
        assert snapshot(user)=={"untouched.txt":hashlib.sha256(b"untouched").hexdigest()}
print("JET2_FIXTURE_OUTPUT PASS: precreated empty directory, no overwrite")
