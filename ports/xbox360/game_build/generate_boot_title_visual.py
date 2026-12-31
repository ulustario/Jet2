#!/usr/bin/env python3
"""Variante di prova del disegno animato originale del titolo; solo forme artificiali."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title_demo_entry import generate as generate_entry
from generate_boot_title import title_dat as base_dat, title_bin as base_bin, demo as base_demo
from generate_boot_sequence import section, texture, model

MARKER=b"JET2_TITLE_VISUAL_FIXTURE_V1\n"
DURATION=180
FRAMES=24
KEY=0xD1000009
X_SHIFT=24.0
NAMES=("Title","TitleE","TitleF","TitleG","TitleS")

def rectangle():
    # Reticolo del titolo indipendente dal gioco, un nodo rigido e due
    # triangoli. In SetView originale l'occhio e' (32,-24,-3900).
    # All'inizio x14..26, alla fine x38..50; y -30..-18.
    # Il titolo stock lascia CULL_BACK attivo (0x901); il gate stage
    # invece disattiva il culling. Ordine front-face orario su framebuffer Y-down.
    verts=((14.,-18.,0.,0.),(14.,-30.,0.,1.),
           (26.,-30.,1.,1.),(26.,-18.,1.,0.))
    node,mesh,vertices=0x80,0x20,4*32
    offv=node+mesh;offi=offv+vertices
    data=bytearray(16+offi+12)
    struct.pack_into("<4sIII",data,0,b"MDLB",1,0,0)
    struct.pack_into("<I",data,16,node)
    struct.pack_into("<4f",data,16+0x10,20.,-24.,0.,9.)
    struct.pack_into("<8I",data,16+node,offv,4,0x112,32,offi,6,0,0)
    for i,(x,y,u,v) in enumerate(verts):
        struct.pack_into("<8f",data,16+offv+i*32,x,y,0.,0.,0.,1.,u,v)
    struct.pack_into("<6H",data,16+offi,0,2,1,0,3,2)
    return bytes(data)

def title_dat():
    # BC1 pieno magenta, texture key preesistente, nessuna grafica commerciale.
    tex=texture(8)[:32]+struct.pack("<HHI",0xF81F,0,0)
    models=[model(1.0+i*0.125) for i in range(7)]
    models[3]=rectangle()
    return section([section([tex]),section(models)],b"MULT")

def title_bin():
    # Il normale loader assegna il banco di chiavi di ogni slot al CModel.
    keys=[None]*7
    keys[3]=struct.pack("<II",1,KEY)
    # Posa iniziale stabile per sei frame, traslazione lineare 12 frame,
    # posa finale stabile per sei frame. Un solo osso, solo traslazione.
    xs=[0.0]*6+[X_SHIFT*(i+1)/12 for i in range(12)]+[X_SHIFT]*6
    assert len(xs)==FRAMES
    motion=struct.pack("<BBHI4I",1,1,FRAMES,8,1,24,0,0)
    motion+=b"".join(struct.pack("<3f",x,0.,0.) for x in xs)
    return section([section(keys),section([motion])],b"MULT")

def demo():
    # Il titolo originale aspetta 61 tick prima di disegnare la prima
    # posa e CPlayDemo sfuma il segmento finale negli ultimi 60 tick.
    # 180 lascia 35 tick di posa finale prima della vera dissolvenza.
    out=bytearray(base_demo())
    struct.pack_into("<I",out,24,DURATION)
    struct.pack_into("<H",out,104,0x8000|DURATION)
    struct.pack_into("<I",out,112,DURATION)
    return bytes(out)

def digest(data):
    return {"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest()}

def generate(base):
    generate_entry(base)
    fixture=base/"fixture"
    replacements={}
    for name in NAMES:
        replacements[f"Media/Title/{name}.dat"]=(base_dat(),title_dat())
        replacements[f"Media/Title/{name}.bin"]=(base_bin(),title_bin())
    replacements["Media/Title/playdemo00.dat"]=(base_demo(),demo())
    files={}
    for name,(expected,payload) in replacements.items():
        path=fixture/name
        if path.read_bytes()!=expected:
            raise ValueError("unexpected freshly generated title fixture: "+name)
        path.write_bytes(payload)
        files[name]=digest(payload)
    for path in base.glob("*_manifest.json"):
        m=json.loads(path.read_text())
        dirty=False
        for name,value in files.items():
            if name in m.get("files",{}):
                m["files"][name]=value;dirty=True
        if path.name=="synthetic_title_manifest.json":
            m.update(motion_frames=FRAMES,demo_frames=DURATION);dirty=True
        if path.name=="synthetic_title_demo_entry_manifest.json":
            m["demo_frames"]=DURATION;dirty=True
        if dirty:path.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    with (fixture/"synthetic_title_visual.id").open("xb") as f:f.write(MARKER)
    files["synthetic_title_visual.id"]=digest(MARKER)
    manifest={"schema":1,"synthetic":True,"goal":"original CTitleScreen states 1/2, real textured animated slot3",
              "demo_frames":DURATION,"motion_frames":FRAMES,"texture_key":KEY,
              "mesh_flags":0x112,"vertices":4,"triangles":2,"translation_x":X_SHIFT,
              "files":files}
    with (base/"synthetic_title_visual_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_VISUAL_FIXTURE",sum(v["bytes"] for v in files.values()))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    generate(p.parse_args().out.resolve())
