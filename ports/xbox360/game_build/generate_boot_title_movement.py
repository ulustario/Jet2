#!/usr/bin/env python3
"""Replay con input non neutro: geometria, ossa, pose e silenzio inventati."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title_replay import generate as generate_replay, replay_demo
from generate_boot_player_spawn import MOTION_INDICES, full_shared, physical_stats, pose_motion
from generate_boot_character_script import tables
from generate_boot_sequence import section

MARKER=b"JET2_TITLE_MOVEMENT_FIXTURE_V1\n"
MAGNITUDE=0x7fff
# PlayerAnimation::PoseSkating/PoseSkatingFast: EntryAnimation 0..7.
# PoseSlopeBlend (rilascio): 0xE/0xF. Include varianti tired e pose idle precedenti.
ADDITIONAL_MOTIONS=(0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x41,0x42,0x43,0x44,
                    0x4D,0x4E,0x4F,0x50,0x5D,0x5E)
def movement_demo():
    out=bytearray(replay_demo())
    struct.pack_into("<H",out,106,MAGNITUDE)
    return bytes(out)

def movement_shared():
    indices=sorted(set(MOTION_INDICES+ADDITIONAL_MOTIONS))
    motions=[None]*(max(indices)+1)
    for index in indices:motions[index]=pose_motion(index)
    return section([section([physical_stats(101)]),section(motions),None,section([tables()])],b"MULT")

def digest(payload):
    return {"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}

def generate(base):
    generate_replay(base)
    fixture=base/"fixture"
    changes={
        "Media/Title/playdemo00.dat":(replay_demo(),movement_demo()),
        "Media/Player/NSizeCom.bin":(full_shared(),movement_shared())
    }
    files={}
    for name,(expected,payload) in changes.items():
        path=fixture/name
        if path.read_bytes()!=expected:
            raise ValueError("unexpected prior replay fixture: "+name)
        path.write_bytes(payload)
        files[name]=digest(payload)
    for path in base.glob("*_manifest.json"):
        manifest=json.loads(path.read_text())
        dirty=False
        for name in changes:
            if name in manifest.get("files",{}):
                manifest["files"][name]=files[name]
                dirty=True
        if dirty:path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    # Il marker replay neutro deve rimanere valido per le verifiche di ascendenza.
    with (fixture/"synthetic_title_movement.id").open("xb") as f:f.write(MARKER)
    files["synthetic_title_movement.id"]=digest(MARKER)
    manifest={"schema":1,"synthetic":True,"runs":[[8,MAGNITUDE,0,0],[12,0,0,0]],
              "motion_indices":sorted(set(MOTION_INDICES+ADDITIONAL_MOTIONS)),
              "goal":"original title replay movement, flat floor, accelerate and coast","files":files}
    with (base/"synthetic_title_movement_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_MOVEMENT_FIXTURE",sum(v["bytes"] for v in files.values()))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    generate(p.parse_args().out.resolve())
