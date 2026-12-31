#!/usr/bin/env python3
"""Variante della demo sintetica con tempo sufficiente per il menu interattivo."""
import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path
from generate_boot_title import demo as base_demo, title_dat as base_title_dat
from generate_boot_sequence import section, model, texture
from generate_boot_title_demo_entry import generate as generate_entry, adx_diagnostic_silence

MARKER=b"JET2_TITLE_MENU_INPUT_FIXTURE_V1\n"
DURATION=180
SILENCE_RATE=48000
SILENCE_SAMPLES=SILENCE_RATE*60
MENU_INITIAL_COLORS=(0xFF224466,0xFF336699,0xFF4488CC)
LANGUAGES=("Title","TitleE","TitleF","TitleG","TitleS")

def visible_model(index):
    # Coordinate artificiali nel frustum originale del titolo. I tre
    # rettangoli sono separati da almeno 6 unità in Y, nessuna sovrapposizione.
    # Il winding -Z è rivolto all'occhio originale (32,-24,-3900), con back cull.
    if index < 4:
        out=bytearray(model(1.0+index*0.125))
        x,y=14.,-10.-10.*index
        struct.pack_into("<4f",out,16+0x10,x,y,0,3.)
        vert,index_off=160,256
        for i in range(3):
            at=16+vert+i*32
            px,py=struct.unpack_from("<2f",out,at)
            struct.pack_into("<2f",out,at,px+x,py+y)
            struct.pack_into("<f",out,at+20,-1.)
        struct.pack_into("<3H",out,16+index_off,0,2,1)
        return out
    x0,x1=44.,54.
    y1=-10.-12.*(index-4);y0=y1-4.
    verts=((x0,y1,0.,0.),(x0,y0,0.,1.),(x1,y0,1.,1.),(x1,y1,1.,0.))
    node,mesh,vertices=0x80,0x20,4*32
    offv=node+mesh;offi=offv+vertices
    out=bytearray(16+offi+12)
    struct.pack_into("<4sIII",out,0,b"MDLB",1,0,0)
    struct.pack_into("<I",out,16,node)
    struct.pack_into("<4f",out,16+0x10,(x0+x1)/2,(y0+y1)/2,0.,6.)
    struct.pack_into("<16f",out,16+0x20,*[float(i%5==0) for i in range(16)])
    struct.pack_into("<8I",out,16+node,offv,4,0x112,32,offi,6,0,0)
    for i,(x,y,u,v) in enumerate(verts):
        struct.pack_into("<8f",out,16+offv+i*32,x,y,0.,0.,0.,-1.,u,v)
    struct.pack_into("<6H",out,16+offi,0,2,1,0,3,2)
    return out

def menu_model(index):
    # SetPartColour reale indicizza lo slot di materiale senza accettare -1.
    # Aggiunge un PackedMaterial LE distinto per ogni slot4/5/6.
    out=visible_model(index)
    out.extend(bytes((-len(out))%4))
    offset=len(out)-16
    struct.pack_into("<I",out,16+4,offset)
    struct.pack_into("<I",out,16+0x6C,1)
    out.extend(struct.pack("<4If",MENU_INITIAL_COLORS[index-4],0,0xFFFFFFFF,0,1.0))
    return bytes(out)

def menu_title_dat():
    models=[visible_model(i) if i<4 else menu_model(i) for i in range(7)]
    return section([section([texture(8)]),section(models)],b"MULT")

def menu_demo():
    out=bytearray(base_demo())
    struct.pack_into("<I",out,24,DURATION) # durata entry
    struct.pack_into("<H",out,104,0x8000|DURATION) # preset neutro, nessun spawn
    struct.pack_into("<I",out,112,DURATION) # durata camera statica
    return bytes(out)

def generate(base):
    generate_entry(base)
    fixture=base/"fixture"
    # B51: 130 logged hitches total 10.1659 seconds from ADX READY to
    # EOF/state mismatch. 180 logical ticks on WARP can take >15s. Keep
    # only the menu descendant's diagnostic stream alive for 60s; older
    # title fixtures continue using their 10s byte-identical silence.
    old_silence=adx_diagnostic_silence();menu_silence=adx_diagnostic_silence(SILENCE_SAMPLES)
    audio_name="Media/Z_ADX/BGM/title.adx"
    changes={"Media/Title/playdemo00.dat":(base_demo(),menu_demo()),
             audio_name:(old_silence,menu_silence)}
    diagnostic={"rate":SILENCE_RATE,"channels":2,"samples":SILENCE_SAMPLES,
                "all_zero_pcm":True,"loop":False,"crc32":f"{zlib.crc32(menu_silence):08x}"}
    for lang in LANGUAGES:
        changes[f"Media/Title/{lang}.dat"]=(base_title_dat(),menu_title_dat())
    def digest(b):return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest()}
    files={}
    for name,(expected,payload) in changes.items():
        path=fixture/name
        if path.read_bytes()!=expected:
            raise ValueError("unexpected freshly generated title fixture: "+name)
        path.write_bytes(payload);files[name]=digest(payload)
    for path in base.glob("*_manifest.json"):
        manifest=json.loads(path.read_text())
        dirty=False
        for name in changes:
            if name in manifest.get("files",{}):
                manifest["files"][name]=files[name];dirty=True
        if "demo_frames" in manifest:
            manifest["demo_frames"]=DURATION;dirty=True
        if audio_name in manifest.get("files",{}) and "adx_diagnostic" in manifest:
            manifest["adx_diagnostic"]=diagnostic;dirty=True
        if dirty:path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    with (fixture/"synthetic_title_menu_input.id").open("xb") as f:f.write(MARKER)
    manifest={"schema":1,"synthetic":True,"duration":DURATION,
              "goal":"original title state machine with scripted XAM boundary; no selection",
              "menu_material_colors":MENU_INITIAL_COLORS,"adx_diagnostic":diagnostic,
              "files":dict(files,**{"synthetic_title_menu_input.id":digest(MARKER)})}
    with (base/"synthetic_title_menu_input_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_MENU_INPUT_FIXTURE",sum(v["bytes"] for v in manifest["files"].values()))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    generate(p.parse_args().out.resolve())
