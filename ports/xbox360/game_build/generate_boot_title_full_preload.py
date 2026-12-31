#!/usr/bin/env python3
"""Terza estensione: dati del preload per Stg10 e Mark PRESS/DEFAULT."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title_preload_actors import generate as generate_actors
from generate_boot_mission import mission_bin,stage_bin,stage_modelset,stage_extras,mark_pixels
from generate_boot_sequence import section,motion
MARKER=b"JET2_TITLE_FULL_PRELOAD_FIXTURE_V1\n"
CACHE="save/cache/Media/Mark/DEFAULT"

def generate(base):
    generate_actors(base)
    fixture=base/"fixture"
    # La vera tabella CFileLoader usa stageId=0x10000 (major1 minor0).
    # Cambia solo il proprio BIN appena generato, non la fixture corta.
    mission=fixture/"Media/Mission/mssn0090.bin"
    old=mission_bin()
    if mission.read_bytes()!=old:raise ValueError("unexpected freshly generated mission")
    new=bytearray(old);struct.pack_into("<I",new,0,0x10000)
    mission.write_bytes(new)
    previous=base/"synthetic_title_preload_manifest.json"
    manifest=json.loads(previous.read_text())
    manifest["stage_id"]=0x10000
    manifest["files"]["Media/Mission/mssn0090.bin"]={"bytes":len(new),"sha256":hashlib.sha256(new).hexdigest()}
    previous.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    # FileManager::makeStagePath usa Stg10_ (capitolo 00/missione90 e'
    # indipendente dal major/minor del livello). Due set distinti e motion.
    # Mark PRESS: non prepopolare JTX in Z:; WriteTagTexture deve scriverli
    # realmente. Keep marker non-JTX conserva la directory nel bundle ZIP.
    files={"synthetic_title_full_preload.id":MARKER,
           "Media/Stage/Stg10_.bin":stage_bin(),
           "Media/Stage/Stg10_t.bin":section([section([motion()])],b"MULT"),
           "Media/Stage/Stg10_t.dat":stage_extras(),
           "Media/Stage/Stg10_00.dat":stage_modelset(0),
           "Media/Stage/Stg10_01.dat":stage_modelset(1),
           "Media/Mark/PRESS/JSRF_TEXS_0.JTX":mark_pixels(0xF800),
           "Media/Mark/PRESS/JSRF_TEXSx0.JTX":mark_pixels(0x07E0),
           CACHE+"/.synthetic-empty-cache":b"Cache output files must be created by the native loader.\n"}
    for name,payload in files.items():
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
    assert not (fixture/CACHE/"JSRF_TEXS0.JTX").exists()
    assert not (fixture/CACHE/"JSRF_TEXS1.JTX").exists()
    manifest={"schema":1,"synthetic":True,"goal":"all 12 CFileLoader preload dependencies; no title execution",
              "mission_id":0x5A,"stage_id":0x10000,"model_sets":2,"mark_press_chapter":0,
              "expected_cache_outputs":[CACHE+"/JSRF_TEXS0.JTX",CACHE+"/JSRF_TEXS1.JTX"],
              "fixed_mark_keys":[0x102,0x103],
              "files":{name:{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
                       for name,payload in files.items()}}
    with (base/"synthetic_title_full_preload_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_SYNTHETIC_TITLE_FULL_PRELOAD_FIXTURE",sum(map(len,files.values())))
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
