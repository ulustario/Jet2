#!/usr/bin/env python3
"""Seconda estensione precaricamento CFileLoader: Effect, People e CarObj."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title_preload import generate as generate_preload
from generate_boot_sequence import section, texture, model, motion, pcm_silence
MARKER=b"JET2_TITLE_PRELOAD_ACTORS_FIXTURE_V1\n"

def inline(records):
    # La famiglia Effect e i bank SE hanno entry fisicamente inline.
    out=bytearray(struct.pack("<4sIII",b"NORM",len(records),0,0))
    for i,rec in enumerate(records):
        payload=rec or b""
        at=len(out);after=at+16+len(payload)
        out.extend(struct.pack("<IIII",at+16 if payload else 0,after if i+1<len(records) else 0,len(payload),0))
        out.extend(payload)
    return bytes(out)

def params():
    # Un point sprite artificiale, durata/size/color finiti. Non riprodurre
    # i parametri delle particelle originali. Modello non richiesto.
    p=bytearray(0x66C)
    struct.pack_into("<3f",p,0x10C,0,1,0) # direzione normalizzata
    struct.pack_into("<9f",p,0x13C,*([0.25]*9))
    struct.pack_into("<12i",p,0x16C,*([128]*12))
    struct.pack_into("<ii",p,0x210,1,1) # rate, duration
    struct.pack_into("<i",p,0x21C,30) # vita
    struct.pack_into("<iii",p,0x23C,1,1,1) # colonne/righe/frameLength
    struct.pack_into("<i",p,0x24C,1)
    struct.pack_into("<f",p,0x2D8,1)
    struct.pack_into("<II",p,0x64C,0,0xFFFFFFFF)
    # CopyEffectRecords(current+0x30): due header interni da 16 byte
    # e file header + un flag DWORD per ogni ParticleParams (stride 0x670).
    return bytes(32)+struct.pack("<III",0,1,0)+p

def effect(count,stage=False):
    dat=[];bin=[]
    if stage:dat.append(inline([texture(24),texture(25)]))
    for i in range(count):
        # Una texture BC1 distinta per record, nessun mesh animato.
        tex=texture((64 if stage else 26)+i)
        dat.extend([params(),inline([tex]),inline([])])
        bin.extend([inline([]),inline([])])
    return inline(dat),inline(bin)

def people():
    key=0xD1000001+80
    keys=struct.pack("<II",1,key)
    return (section([section([keys]),section([motion()]),section([motion()])],b"MULT"),
            section([section([texture(80)]),section([model(1.0)])],b"MULT"))

def car():
    # Track ha due punti con distanza crescente e lunghezza finale 10.
    track=struct.pack("<II",2,10)+struct.pack("<I3fI3f",0,0,0,0,10,10,0,0)
    key1,key2=(0xD1000001+i for i in (81,82))
    kb=lambda key:section([struct.pack("<II",1,key)])
    return (section([section([track]),kb(key1),kb(key2)]+[section([])]*4,b"MULT"),
            section([section([texture(81)]),section([texture(82)]),section([model(0.75)]),section([model(1.5)])],b"MULT"))

def generate(base):
    generate_preload(base)
    # g_effectRecordIds6: 37 indici prima di -1; id1 usa g_effectRecordIds0: 12.
    ed6,eb6=effect(37);ed1,eb1=effect(12,True)
    pb,pd=people();cb,cd=car()
    # Banche SE esplicitamente SILENZIO sintetico, nessuna musica/effetto del gioco.
    files={"synthetic_title_preload_actors.id":MARKER,
           "Media/Effect/ptcl_ply.dat":ed6,"Media/Effect/ptcl_ply.bin":eb6,
           "Media/Effect/ptcl01.dat":ed1,"Media/Effect/ptcl01.bin":eb1,
           "Media/People/People01.dat":pd,"Media/People/People01.bin":pb,
           "Media/StgObj/CarObj01.dat":cd,"Media/StgObj/CarObj01.bin":cb,
           "Media/Sounds/SE/se_stg01.dat":inline([pcm_silence()]*41),
           "Media/Sounds/SE/se_pple.dat":inline([pcm_silence()]*31)}
    for name,payload in files.items():
        path=base/"fixture"/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
    manifest={"schema":1,"synthetic":True,"goal":"CFileLoader index5..7 real preload; no active actors",
              "effect_records":{"6":37,"1":12},"sound_banks":{"52":41,"50":31},
              "people_models":1,"car_models":2,"car_track_points":2,
              "files":{name:{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()} for name,payload in files.items()}}
    with (base/"synthetic_title_preload_actors_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_SYNTHETIC_TITLE_PRELOAD_ACTORS_FIXTURE",sum(map(len,files.values())))
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
