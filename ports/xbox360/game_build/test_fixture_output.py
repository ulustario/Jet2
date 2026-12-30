#!/usr/bin/env python3
"""Regressione batch25: Ninja crea la directory OUTPUT in anticipo."""
import hashlib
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
        # Anche una fixture già generata non va sovrascritta.
        assert run(script,base).returncode!=0
        assert snapshot(base)==before
        user=Path(work)/(script+"-nonempty")
        user.mkdir()
        (user/"untouched.txt").write_bytes(b"untouched")
        assert run(script,user).returncode!=0
        assert snapshot(user)=={"untouched.txt":hashlib.sha256(b"untouched").hexdigest()}
print("JET2_FIXTURE_OUTPUT PASS: precreated empty directory, no overwrite")
