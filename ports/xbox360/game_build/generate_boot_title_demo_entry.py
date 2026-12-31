#!/usr/bin/env python3
"""Fixture per il primo ingresso originale CPlayDemo/CTitleScreen (nessuna musica)."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_logo_frame import generate as generate_logo
from generate_boot_mission import stage_bin
from generate_boot_stage_floor import floor_stage_bin

MARKER=b"JET2_TITLE_DEMO_ENTRY_FIXTURE_V1\n"
SAMPLES=2880000 # 60 s finite: WARP e audio avanzano con clock distinti
RATE=48000

def adx_diagnostic_silence(samples=SAMPLES):
    # Stesso schema BE, ADX v3 non cifrato, di adx_stream_fixture.hpp.
    # Tutti i blocchi ADPCM hanno scale e nibble zero: silenzio diagnostico,
    # non un brano, non un'approssimazione della musica del gioco.
    assert samples%32==0 and samples>=0x2000
    header=bytearray(52)
    struct.pack_into(">HH4BIIH",header,0,0x8000,48,3,18,4,2,RATE,samples,500)
    header[18]=3
    header[46:52]=b"(c)CRI"
    footer=struct.pack(">HH",0x8001,14)+bytes(14)
    return bytes(header)+bytes((samples//32)*2*18)+footer

def generate(base):
    generate_logo(base, full_cache=True)
    fixture=base/"fixture"
    # Stage ora viene davvero costruito da CMission::setupFromBin. Riusa la
    # geometria artificiale del gate floor già separatamente verificata.
    stage=fixture/"Media/Stage/Stg10_.bin"
    if stage.read_bytes()!=stage_bin():
        raise ValueError("unexpected freshly generated base stage")
    geometry=floor_stage_bin();stage.write_bytes(geometry)
    mf=base/"synthetic_title_full_preload_manifest.json"
    manifest=json.loads(mf.read_text())
    manifest["files"]["Media/Stage/Stg10_.bin"]={"bytes":len(geometry),"sha256":hashlib.sha256(geometry).hexdigest()}
    mf.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    files={"synthetic_title_demo_entry.id":MARKER,
           "Media/Z_ADX/BGM/title.adx":adx_diagnostic_silence()}
    for name,payload in files.items():
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
    manifest={"schema":1,"synthetic":True,"goal":"first original CPlayDemo entry, real setupFromBin/CreateStage+title actor",
              "mission_id":0x5A,"stage_id":0x10000,"demo_frames":60,
              "adx_diagnostic":{"rate":RATE,"channels":2,"samples":SAMPLES,"all_zero_pcm":True},
              "geometry":{"vertices":4,"triangles":2,"height":0,"surface_flags":0x41},
              "files":{name:{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
                       for name,payload in files.items()}}
    with (base/"synthetic_title_demo_entry_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_DEMO_ENTRY_FIXTURE",sum(map(len,files.values())))
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
