#!/usr/bin/env python3
"""Genera un pavimento sintetico per il percorso collisione prima del futuro spawn."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_mission import identity
from generate_boot_stage_visibility import generate as generate_stage, visible_stage_bin

MARKER=b"JET2_STAGE_FLOOR_FIXTURE_V1\n"
VERTICES=[(-8.0,0.0,-8.0),(-8.0,0.0,8.0),(8.0,0.0,8.0),(8.0,0.0,-8.0)]
TRIANGLES=[(0,1,2),(0,2,3)]

def packed_triangle(indices):
    # QueryStage interpreta six selectors, indici locali 0..2, non globali.
    points=[VERTICES[i] for i in indices]
    flags=0x41  # interseca i veri mask 0x3293 e 0x40 del player
    for axis in range(3):
        lo=min(range(3),key=lambda i:points[i][axis])
        hi=max(range(3),key=lambda i:points[i][axis])
        flags|=lo<<(16+axis*4)
        flags|=hi<<(18+axis*4)
    packed=sum(index<<(10*i) for i,index in enumerate(indices))
    return struct.pack("<II",packed,flags)

def floor_collisions():
    # CSysColiManager imposta m_lpfSrcStrideBytes a 0x10 per TransformVertices.
    group,model,verts=0x20,0x40,0xB0
    tri=verts+16*len(VERTICES)
    data=bytearray(tri+16)
    box=(-8.0,0.0,-8.0,8.0,0.0,8.0)
    struct.pack_into("<II",data,0,group,1)
    struct.pack_into("<6fII",data,group,*box,model,1)
    struct.pack_into("<6f16f4I",data,model,*box,*identity(),verts,4,tri,2)
    for i,point in enumerate(VERTICES):
        struct.pack_into("<4f",data,verts+16*i,*point,1.0)
    for i,index in enumerate(TRIANGLES):
        data[tri+8*i:tri+8*i+8]=packed_triangle(index)
    return bytes(data)

def floor_stage_bin():
    orig=visible_stage_bin()
    c,r,v=(struct.unpack_from("<I",orig,at)[0] for at in (0,8,16))
    assert r-c==0x20 and c==0xA0
    floor=floor_collisions()
    data=bytearray(orig[:c]+floor+orig[r:])
    delta=len(floor)-(r-c)
    struct.pack_into("<I",data,8,r+delta)
    struct.pack_into("<I",data,16,v+delta)
    return bytes(data)

def generate(base):
    generate_stage(base)
    fixture=base/"fixture"
    path=fixture/"Media/Stage/Stg01_.bin"
    if path.read_bytes()!=visible_stage_bin():
        raise ValueError("unexpected freshly generated stage visibility fixture")
    data=floor_stage_bin()
    path.write_bytes(data)
    marker=fixture/"synthetic_stage_floor.id"
    with marker.open("xb") as f:f.write(MARKER)
    mf=base/"synthetic_mission_manifest.json"
    manifest=json.loads(mf.read_text())
    manifest["goal"]="real Stage collision floor query after setup3, no player or render"
    manifest["floor"]={"vertices":4,"triangles":2,"extent":8,"height":0,"surface_flags":0x41}
    for name,payload in [("Media/Stage/Stg01_.bin",data),("synthetic_stage_floor.id",MARKER)]:
        manifest["files"][name]={"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
    mf.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_STAGE_FLOOR_FIXTURE",len(data))

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
