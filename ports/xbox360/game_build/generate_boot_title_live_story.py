#!/usr/bin/env python3
"""Fixture story live con geometria e silenzio inventati, nessun asset commerciale."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from generate_boot_title_story import generate as generate_story, story_mission
from generate_boot_mission import mission_bin
from generate_boot_character_script import flag, silent_bank
from generate_boot_player_spawn import full_character, misc_files
from generate_boot_title_movement import movement_shared
from generate_boot_stage_floor import floor_stage_bin
from generate_live_stage import live_stage_bin
from generate_live_player_model import live_player_dat

MARKER = b"JET2_TITLE_LIVE_STORY_FIXTURE_V1\n"
FLAGS=tuple(range(0x1B0,0x1B8))
MISSION_FLAGS5=0x62A # ribbon, flare e Giza opzionali assenti dalla fixture

def live_mission():
    out=bytearray(mission_bin())
    struct.pack_into("<I",out,0,0x10000)
    struct.pack_into("<I",out,0x14,MISSION_FLAGS5)
    coord=len(out)
    out.extend(struct.pack("<II3f3i3f",0,0,1.0,0.0,-1.0,0,0,0,0.0,0.0,0.0))
    struct.pack_into("<II",out,0x3C,coord,1)
    a,b,c,d,e,f,g,h=FLAGS
    commands=[(44,[0],[flag(a,False)],[flag(a,True)]),
              (52,[0],[flag(a,True),flag(b,False)],[flag(b,True)]),
              (72,[0,0,0,0,0,0],[flag(b,True),flag(c,False)],[flag(c,True)]),
              (87,[1],[flag(c,True),flag(d,False)],[flag(d,True)]),
              (77,[0],[flag(d,True),flag(e,False)],[flag(e,True)]),
              (87,[1],[flag(e,True),flag(f,False)],[flag(f,True)]),
              (58,[0],[flag(f,True),flag(g,False)],[flag(g,True)]),
              (66,[0],[flag(g,True),flag(h,False)],[flag(h,True)])]
    base=len(out);out.extend(bytes(0x54*len(commands)))
    struct.pack_into("<II",out,0x184,base,len(commands))
    def write(at,opcode,args,conditions,writes):
        for field,values in ((0,conditions),(8,writes)):
            if values:
                offset=len(out);out.extend(struct.pack("<"+"I"*len(values),*values))
                struct.pack_into("<II",out,at+field,offset,len(values))
        struct.pack_into("<I",out,at+16,opcode)
        struct.pack_into("<"+"i"*len(args),out,at+20,*args)
    for i,cmd in enumerate(commands):write(base+i*0x54,*cmd)
    block=len(out);out.extend(bytes(0x54));struct.pack_into("<II",out,0x18C,block,1)
    write(block,230,[0],[flag(h,True)],[])
    at=len(out);out.extend(struct.pack("<17I",254,*([0]*16)));struct.pack_into("<II",out,0x194,at,1)
    return bytes(out)

def digest(b):return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest()}
def generate(base):
    generate_story(base);fixture=base/"fixture"
    changed={"Media/Mission/mssn0101.bin":(story_mission(),live_mission()),
             "Media/Stage/Stg10_.bin":(floor_stage_bin(),live_stage_bin())}
    files={}
    for name,(expected,payload) in changed.items():
        path=fixture/name
        if path.read_bytes()!=expected:raise ValueError("unexpected prior fixture: "+name)
        path.write_bytes(payload);files[name]=digest(payload)
    for manifest_path in base.glob("*_manifest.json"):
        m=json.loads(manifest_path.read_text());dirty=False
        for name in changed:
            if name in m.get("files",{}):m["files"][name]=files[name];dirty=True
        if dirty:manifest_path.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    add={"synthetic_title_live_story.id":MARKER,
         "Media/Player/SSizeCom.bin":movement_shared(),"Media/Player/Yoyo.bin":full_character(),
         "Media/Player/Yoyo.dat":live_player_dat(),"Media/Sounds/SE/p_cmn.dat":silent_bank(36),
         "Media/Sounds/SE/pv_yoyo.dat":silent_bank(26)}
    for name,payload in add.items():
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
        files[name]=digest(payload)
    mb,md=misc_files()
    assert (fixture/"Media/Misc/Misc.bin").read_bytes()==mb and (fixture/"Media/Misc/Misc.dat").read_bytes()==md
    manifest={"schema":1,"synthetic":True,"goal":"original New Game port2, slot0 logical4, real player physics and teardown",
              "mission":0x10001,"stage":0x10000,"character":6,"shared":0,"physical_port":2,"logical_pad":4,
              "flags":list(FLAGS),"mission_flags5":MISSION_FLAGS5,"live_wait_ticks":60,"free_wait_ticks":60,
              "silent_banks":[10,19],"files":files}
    with (base/"synthetic_title_live_story_manifest.json").open("x",encoding="utf-8") as f:f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_LIVE_STORY_FIXTURE",sum(v["bytes"] for v in files.values()))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
