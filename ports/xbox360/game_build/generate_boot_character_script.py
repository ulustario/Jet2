#!/usr/bin/env python3
"""Genera fixture missione/character loader originali, senza player o media commerciali."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_mission import mission_bin
from generate_boot_stage_visibility import generate as generate_stage
from generate_boot_sequence import section, model, texture, motion, pcm_silence

MARKER=b"JET2_CHARACTER_SCRIPT_FIXTURE_V1\n"
FLAG_LOADED, FLAG_WAITED, FLAG_FREED = 0x1A5, 0x1A6, 0x1A7

def flag(index, value):
    # eFLAGLIST_MISSION=0, CSaveData::CheckFlagCondition/WriteStateFlag.
    return (index<<3) | ((1<<19) if value else 0)

def command_mission():
    out=bytearray(mission_bin())
    commands=[
        (45,0,[flag(FLAG_LOADED,False)],[flag(FLAG_LOADED,True)]),
        (87,1,[flag(FLAG_LOADED,True),flag(FLAG_WAITED,False)],[flag(FLAG_WAITED,True)]),
        (59,0,[flag(FLAG_WAITED,True),flag(FLAG_FREED,False)],[flag(FLAG_FREED,True)]),
    ]
    base=len(out)
    out.extend(bytes(0x54*len(commands)))
    struct.pack_into("<II",out,0x184,base,len(commands))
    for i,(opcode,arg,conditions,writes) in enumerate(commands):
        at=base+i*0x54
        for field,values in ((0,conditions),(8,writes)):
            offset=len(out)
            out.extend(struct.pack("<"+"I"*len(values),*values))
            struct.pack_into("<II",out,at+field,offset,len(values))
        struct.pack_into("<ii",out,at+16,opcode,arg)
    return bytes(out)

def stats(stamina):
    # PlayerStatsBlock, no collider parts: loader exercise only (not physics).
    out=bytearray(0x2D68)
    struct.pack_into("<iifi",out,0,stamina,2,0.25,8)
    struct.pack_into("<f",out,0xA8+0x10,3.5)
    struct.pack_into("<3f",out,0x1E0,1.25,-2.5,4.0)
    return bytes(out)

def tables():
    out=bytearray(0xAF4)
    struct.pack_into("<i",out,0,7)
    return bytes(out)

def shared_bin():
    # Motion index0, shared stats/tables, camera slot absent.
    return section([section([stats(101)]),section([motion()]),None,section([tables()])],b"MULT")

def character_bin():
    # Override stats and motion1 only; motion0/table fallback to shared.
    m=bytearray(motion())
    struct.pack_into("<f",m,36,0.375)
    return section([section([stats(137)]),section([None,bytes(m)]),None,None],b"MULT")

def player_dat():
    # One independent triangle and one BC1, no character's original mesh.
    keys=struct.pack("<II",1,0xD1000001+19)
    return section([section([keys]),section([model(0.75)]),None,None,None,None,None,None,
                    section([texture(19)]),None],b"MULT")

def silent_bank(count):
    # Bank record chain identical to validated synthetic SE_SYS; silence only.
    pcm=pcm_silence()
    data=bytearray(struct.pack("<4sIII",b"NORM",count,0,0))
    for i in range(count):
        at=len(data)
        data.extend(struct.pack("<IIII",at+16,at+16+len(pcm) if i+1<count else 0,len(pcm),0))
        data.extend(pcm)
    return bytes(data)

def generate(base):
    generate_stage(base)
    fixture=base/"fixture"
    mission=fixture/"Media/Mission/mssn0304.bin"
    if mission.read_bytes()!=mission_bin():
        raise ValueError("unexpected freshly generated mission fixture")
    script=command_mission()
    mission.write_bytes(script)
    files={
        "synthetic_character_script.id":MARKER,
        "Media/Player/NSizeCom.bin":shared_bin(),
        "Media/Player/Beat.bin":character_bin(),
        "Media/Player/Beat.dat":player_dat(),
        "Media/Sounds/SE/p_cmn.dat":silent_bank(36),
        "Media/Sounds/SE/pv_beat.dat":silent_bank(26),
    }
    for name,payload in files.items():
        path=fixture/name
        path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f: f.write(payload)
    mf=base/"synthetic_mission_manifest.json"
    manifest=json.loads(mf.read_text())
    manifest["goal"]="original script CMD_LOADCHARACTER, CMD_WAIT, CMD_FREECHARACTER; no player actor"
    manifest["character_script"]={"id":0,"shared_id":1,"mission_flags":[FLAG_LOADED,FLAG_WAITED,FLAG_FREED],"silent_banks":[10,11]}
    files["Media/Mission/mssn0304.bin"]=script
    for name,payload in files.items():
        manifest["files"][name]={"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
    mf.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_CHARACTER_SCRIPT_FIXTURE",sum(map(len,files.values())))
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
