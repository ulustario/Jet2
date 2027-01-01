#!/usr/bin/env python3
"""Fixture artificiale per la finestra missione originale e riconnessione pad2."""
import argparse, hashlib, json, struct
from pathlib import Path
from generate_boot_title_story import generate as generate_story, story_mission
from generate_boot_character_script import flag
from generate_boot_sequence import section, model, motion, texture
MARKER=b"JET2_TITLE_RECONNECT_FIXTURE_V1\n"
RESUME_FLAG=0x1B0
SLOTS=(3,4,15,0x4B,0x62,0x6B,*range(0x6C,0x78),0x80)
MOTIONS=(9,0x12)
def reconnect_mission():
    out=bytearray(story_mission())
    # Resource eFILETYPE_SPRNORM, id0: stock setup loads before the intro.
    resource=len(out);out.extend(struct.pack("<8I",10,0,0,0,0,0,0,0))
    struct.pack_into("<II",out,0x34,resource,1)
    # Immediate EF: no text pointers, intro enabled, missionKind zero.
    start=len(out);out.extend(bytes(0x54));struct.pack_into("<II",out,0x174,start,1)
    write=len(out);out.extend(struct.pack("<I",flag(RESUME_FLAG,True)))
    struct.pack_into("<II",out,start+8,write,1)
    struct.pack_into("<I",out,start+16,239)
    struct.pack_into("<I",out,start+20+7*4,1)
    return bytes(out)
def sprite(index):
    a=bytearray(model(1.+((index%5)*.25)))
    struct.pack_into("<3H",a,16+256,0,2,1)
    for i in range(3):struct.pack_into("<f",a,16+160+32*i+20,-1.)
    a.extend(bytes((-len(a))%4));mat=len(a)-16
    struct.pack_into("<I",a,20,mat);struct.pack_into("<I",a,16+0x6C,1)
    a.extend(struct.pack("<4If",0xFF306090|(index&15),0,0xFFFFFF,0,1.))
    return bytes(a)
def sprnorm():
    keys=[None]*(max(SLOTS)+1);models=keys.copy()
    motions=[None]*(max(MOTIONS)+1)
    for i in SLOTS:
        keys[i]=struct.pack("<I",0)
        models[i]=sprite(i)
    for i in MOTIONS:motions[i]=motion()
    return (section([section(keys),section(motions)],b"MULT"),
            section([section([texture(25),texture(26)]),section(models)],b"MULT"))
def digest(x):return {"bytes":len(x),"sha256":hashlib.sha256(x).hexdigest()}
def generate(base):
    generate_story(base);f=base/"fixture";rel="Media/Mission/mssn0101.bin"
    assert (f/rel).read_bytes()==story_mission()
    m=reconnect_mission();(f/rel).write_bytes(m)
    mf=base/"synthetic_title_story_manifest.json";old=json.loads(mf.read_text());old["files"][rel]=digest(m);mf.write_text(json.dumps(old,sort_keys=True,indent=2)+"\n")
    b,d=sprnorm()
    add={"synthetic_title_reconnect.id":MARKER}
    for suff in ("","1","2","3","4"):
        add[f"Media/Disp/SprNorm{suff}.bin"]=b;add[f"Media/Disp/SprNorm{suff}.dat"]=d
    for name,payload in add.items():
        p=f/name;p.parent.mkdir(parents=True,exist_ok=True)
        with p.open("xb") as h:h.write(payload)
    report={"schema":1,"synthetic":True,"physical_port":2,"resource_type":10,"resume_flag":RESUME_FLAG,"sprite_slots":SLOTS,"motion_slots":MOTIONS,"files":{k:digest(x) for k,x in {rel:m,**add}.items()}}
    (base/"synthetic_title_reconnect_manifest.json").write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
