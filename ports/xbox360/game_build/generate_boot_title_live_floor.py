#!/usr/bin/env python3
"""Variante separata del test visual live: due metà del pavimento sintetico."""
import argparse,hashlib,json,struct
from pathlib import Path
from generate_boot_title_live_visual import generate as generate_visual
from generate_boot_mission import stage_modelset
from generate_boot_stage_floor import VERTICES,TRIANGLES

MARKER=b"JET2_TITLE_LIVE_FLOOR_FIXTURE_V1\n"
COLORS=(0x07ff,0xffe0) # ciano/giallo opachi, diversi dal player magenta
KEYS=(0xD2000001,0xD2000002)

def vertices(i):
    # Le due metà insieme coincidono esattamente con il rettangolo di collisione.
    x0,x1=((-8.,0.),(0.,8.))[i]
    return ((x0,0.,-8.),(x0,0.,8.),(x1,0.,8.),(x1,0.,-8.))

def floor_model(i):
    assert VERTICES==[(-8.,0.,-8.),(-8.,0.,8.),(8.,0.,8.),(8.,0.,-8.)]
    assert TRIANGLES==[(0,1,2),(0,2,3)]
    node,mesh,vertbytes=0x80,0x20,4*32
    offv=node+mesh;offi=offv+vertbytes
    data=bytearray(16+offi+12)
    struct.pack_into("<4sIII",data,0,b"MDLB",1,0,0)
    struct.pack_into("<I",data,16,node)
    # SphereVisibility stock; world baked, zero translation like stage_frame.
    struct.pack_into("<4f",data,16+0x10,(-4.,4.)[i],0.,0.,9.)
    struct.pack_into("<3f",data,16+0x20,0.,0.,0.)
    struct.pack_into("<8I",data,16+node,offv,4,0x112,32,offi,6,0,0)
    for j,(xyz,uv) in enumerate(zip(vertices(i),((0.,0.),(0.,1.),(1.,1.),(1.,0.)))):
        struct.pack_into("<8f",data,16+offv+j*32,*xyz,0.,1.,0.,*uv)
    struct.pack_into("<6H",data,16+offi,0,1,2,0,2,3)
    return bytes(data)

def modelset(i):
    key=KEYS[i];color=COLORS[i];data=floor_model(i)
    tex=bytearray(32)
    struct.pack_into("<I",tex,0,key)
    struct.pack_into("<H",tex,0x14,4)
    struct.pack_into("<I",tex,0x18,0x101)
    tex.extend(struct.pack("<HHI",color,0,0))
    return struct.pack("<6I",1,i,len(data),2,1,key)+data+struct.pack("<2I",0,len(tex))+tex+struct.pack("<I",0)

def digest(b):return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest()}
def generate(base):
    generate_visual(base)
    fixture=base/"fixture";changes={}
    for i in range(2):
        label=f"Media/Stage/Stg10_{i:02}.dat";path=fixture/label;payload=modelset(i)
        if path.read_bytes()!=stage_modelset(i):raise ValueError("unexpected visual fixture stage modelset")
        path.write_bytes(payload);changes[label]=digest(payload)
    for p in base.glob("*_manifest.json"):
        m=json.loads(p.read_text());dirty=False
        for n in changes:
            if n in m.get("files",{}):m["files"][n]=changes[n];dirty=True
        if dirty:p.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    with (fixture/"synthetic_title_live_floor.id").open("xb") as f:f.write(MARKER)
    changes["synthetic_title_live_floor.id"]=digest(MARKER)
    m={"schema":1,"synthetic":True,"goal":"same collision floor, actual stock stage and player overlap depth",
       "keys":KEYS,"colors_rgb565":COLORS,"vertices":[vertices(i) for i in range(2)],"files":changes}
    with (base/"synthetic_title_live_floor_manifest.json").open("x") as f:f.write(json.dumps(m,indent=2,sort_keys=True)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
