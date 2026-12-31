#!/usr/bin/env python3
"""Variante indipendente replay CMD72; solo dati geometrici e silenzio inventati."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title_demo_entry import generate as generate_entry
from generate_boot_title import demo as base_demo
from generate_boot_mission import mission_bin
from generate_boot_player_spawn import full_shared, full_character, full_dat
from generate_boot_character_script import silent_bank

MARKER = b"JET2_TITLE_REPLAY_FIXTURE_V1\n"
RUNS = (8, 12)
DURATION = 60

def replay_mission():
    out = bytearray(mission_bin())
    struct.pack_into("<I",out,0,0x10000) # stesso Stg10_ del preload reale
    struct.pack_into("<I",out,0x14,0x2A) # flag stock: disabilita ribbon opzionali
    resource = len(out)
    # Resource 0x20: eFILETYPE_PLAYER=2, Beat=0, condizioni/writes vuoti
    out.extend(struct.pack("<8I",2,0,0,0,0,0,0,0))
    struct.pack_into("<II",out,0x34,resource,1)
    command = len(out)
    out.extend(bytes(0x54))
    struct.pack_into("<II",out,0x174,command,1)
    # CMD_SPAWNPLAYER: slot0, controller=-1, team=0, previewList=0, flags=0.
    # Il mode1 del titolo prende il preset originale KEYRECORD_BASE,
    # non crea coordinate o giocatore artificiali nell'harness.
    struct.pack_into("<i6i",out,command+16,72,0,-1,0,0,0,0)
    return bytes(out)

def replay_demo():
    player, stream, camera = 52, 104, 120
    original=base_demo()
    out=bytearray(original[:stream])
    struct.pack_into("<I",out,24,DURATION)
    struct.pack_into("<I",out,44,camera)
    for i,frames in enumerate(RUNS):
        out.extend(struct.pack("<4H",frames|(0x8000 if i+1==len(RUNS) else 0),0,0,0))
    assert len(out)==camera
    out.extend(original[112:])
    assert len(out)==168
    return bytes(out)

def digest(payload):
    return {"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}

def generate(base):
    generate_entry(base)
    fixture=base/"fixture"
    previous=bytearray(mission_bin());struct.pack_into("<I",previous,0,0x10000)
    replacements={
      "Media/Mission/mssn0090.bin":(bytes(previous),replay_mission(),"synthetic_title_preload_manifest.json"),
      "Media/Title/playdemo00.dat":(base_demo(),replay_demo(),"synthetic_title_manifest.json")}
    files={}
    for name,(expected,payload,manifest_name) in replacements.items():
        path=fixture/name
        if path.read_bytes()!=expected:raise ValueError("unexpected prior fixture: "+name)
        path.write_bytes(payload);files[name]=digest(payload)
        manifest_path=base/manifest_name
        manifest=json.loads(manifest_path.read_text())
        manifest["files"][name]=digest(payload)
        manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    add={"synthetic_title_replay.id":MARKER,
         "Media/Player/NSizeCom.bin":full_shared(),
         "Media/Player/Beat.bin":full_character(),
         "Media/Player/Beat.dat":full_dat(),
         "Media/Sounds/SE/p_cmn.dat":silent_bank(36),
         "Media/Sounds/SE/pv_beat.dat":silent_bank(26)}
    for name,payload in add.items():
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
        files[name]=digest(payload)
    # Record replaced data in every ancestry manifest that lists those paths.
    for path in base.glob("*_manifest.json"):
        m=json.loads(path.read_text()); dirty=False
        for name in replacements:
            if name in m.get("files",{}) and m["files"][name]!=files[name]:
                m["files"][name]=files[name];dirty=True
        if dirty:path.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    manifest={"schema":1,"synthetic":True,"goal":"real title mode CMD72 and original multi-run input playback",
              "mission":0x5A,"stage":0x10000,"character":0,"resource_type":2,"slot":0,
              "runs":RUNS,"terminal_state":6,"duration":DURATION,"silent_banks":[10,11],"files":files}
    with (base/"synthetic_title_replay_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_REPLAY_FIXTURE",sum(a["bytes"] for a in files.values()))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
