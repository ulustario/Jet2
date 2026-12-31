#!/usr/bin/env python3
"""Prima estensione di precaricamento originale: missione, misc e stage object."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title import generate as generate_title
from generate_boot_mission import mission_bin, mission_dat
from generate_boot_sequence import section, texture, model, motion
MARKER = b"JET2_TITLE_PRELOAD_FIXTURE_V1\n"

def misc():
    # Niente camere/animazioni obbligatorie durante preload. Una texture
    # nello slot 2 (identico percorso già verificato dal gate player).
    return section([None,None],b"MULT"),section([section([None,None,texture(21)])]+[None]*7,b"MULT")

def stage_object():
    # FileNumber=1, model index0: SetupStageObjectModel default 0x20000800
    # usa TextureKeyForKind(1), non gli indici shader stage texture 4..7.
    # Record fisicamente presenti: una lista key, una motion, un modello,
    # una texture; nessuna collisione, parent/child, table o box non richiesta.
    key = 0xD1000001+22
    keys = struct.pack("<II", 1, key)
    bin = section([section([keys]),section([motion()])] + [section([])]*4,b"MULT")
    dat = section([section([texture(22)]),section([]),section([model(1.25)])],b"MULT")
    return bin,dat

def generate(base):
    generate_title(base)
    mb,md=misc()
    sb,sd=stage_object()
    # CFileLoader IDS[1,2]=0x5A; FileManager format chapter/digits=00/90.
    files={"synthetic_title_preload.id":MARKER,
           "Media/Mission/mssn0090.bin":mission_bin(),
           "Media/Mission/mssn0090.dat":mission_dat(),
           "Media/Misc/Misc.bin":mb,"Media/Misc/Misc.dat":md,
           "Media/StgObj/StgObj11.bin":sb,"Media/StgObj/StgObj11.dat":sd}
    fixture=base/"fixture"
    for name,payload in files.items():
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
    manifest={"schema":1,"synthetic":True,"goal":"CFileLoader index0..4, stop before EFFECT index5",
              "mission_id":0x5A,"tags":1,"stage_id":1,
              "misc_key":0xD1000001+21,"stageobj_texture_key":0xD1000001+22,
              "stageobj_file_number":1,"stageobj_model_id":0x400,
              "files":{name:{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
                       for name,payload in files.items()}}
    with (base/"synthetic_title_preload_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_SYNTHETIC_TITLE_PRELOAD_FIXTURE",sum(map(len,files.values())))
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
