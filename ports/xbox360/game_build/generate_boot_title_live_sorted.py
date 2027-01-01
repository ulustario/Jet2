#!/usr/bin/env python3
"""Variante separata del pavimento live: due oggetti sorted BC2 artificiali."""
import argparse,hashlib,json,struct
from pathlib import Path
from generate_boot_title_live_floor import generate as generate_floor, modelset as floor_set, floor_model
from generate_live_stage import live_stage_bin
from generate_boot_mission import identity

MARKER=b"JET2_TITLE_LIVE_SORTED_FIXTURE_V1\n"
KEYS=(0xD2000003,0xD2000004)
COLORS=(0x001f,0xf800) # near blu, far rosso; ordine disco deliberatamente invertito
TRANSLATIONS=((6.,12.,-2.),(6.,12.,4.))
OFFSETS=(.125,.375)
VERTS=((-3.,-2.5,0.),(-3.,2.5,0.),(3.,2.5,0.),(3.,-2.5,0.))

def sorted_model():
    node,mesh,vertbytes=0x80,0x20,4*32
    offv=node+mesh;offi=offv+vertbytes
    data=bytearray(16+offi+12)
    struct.pack_into("<4sIII",data,0,b"MDLB",1,0,0)
    struct.pack_into("<I",data,16,node)
    # Local positions only. StageBin::DrawSorted applies StageObject.matrix.
    struct.pack_into("<4f",data,16+0x10,0.,0.,0.,4.)
    struct.pack_into("<3f",data,16+0x20,0.,0.,0.)
    struct.pack_into("<8I",data,16+node,offv,4,0x112,32,offi,6,0,0)
    for j,(xyz,uv) in enumerate(zip(VERTS,((0.,1.),(0.,0.),(1.,0.),(1.,1.)))):
        struct.pack_into("<8f",data,16+offv+j*32,*xyz,0.,0.,-1.,*uv)
    struct.pack_into("<6H",data,16+offi,0,1,2,0,2,3)
    return bytes(data)

def modelset(i):
    base=floor_set(i);old_record=24+len(floor_model(i))
    assert base[old_record:old_record+4]==bytes(4) and base[-4:]==bytes(4)
    data=sorted_model();texture=bytearray(32)
    struct.pack_into("<I",texture,0,KEYS[i]);struct.pack_into("<H",texture,0x14,4)
    struct.pack_into("<I",texture,0x18,0x206) # BC2/DXT3, source Xbox360Mark
    texture.extend(bytes([0x88]*8)+struct.pack("<HHI",COLORS[i],0,0))
    record=struct.pack("<6I",1,i+2,len(data),2,1,KEYS[i])+data
    # Keep prior floor mesh and texture bytes exactly; new record before kind0.
    return base[:old_record]+record+bytes(4)+base[old_record+4:-4]+struct.pack("<I",len(texture))+texture+bytes(4)

def sorted_stage_bin():
    data=bytearray(live_stage_bin())
    visual=struct.unpack_from("<I",data,16)[0]
    group=visual+struct.unpack_from("<I",data,visual)[0]
    old=visual+struct.unpack_from("<I",data,group)[0]
    assert struct.unpack_from("<I",data,24)[0]==2 and struct.unpack_from("<I",data,group+4)[0]==2
    assert len(data)%4==0
    # Append a new visual object list: keep old offsets/subregions/collision intact.
    offset=len(data)-visual;data.extend(data[old:old+2*0x50])
    for i,translation in enumerate(TRANSLATIONS):
        matrix=identity();matrix[12:15]=translation
        data.extend(struct.pack("<16f3If",*matrix,i+2,1,0,OFFSETS[i]))
    struct.pack_into("<I",data,24,4)
    struct.pack_into("<II",data,group,offset,4)
    return bytes(data)

def digest(b):return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest()}
def generate(base):
    generate_floor(base);fixture=base/"fixture";changes={}
    for i in range(2):
        name=f"Media/Stage/Stg10_{i:02}.dat";p=fixture/name;new=modelset(i)
        if p.read_bytes()!=floor_set(i):raise ValueError("unexpected prior floor modelset")
        p.write_bytes(new);changes[name]=digest(new)
    name="Media/Stage/Stg10_.bin";p=fixture/name;new=sorted_stage_bin()
    if p.read_bytes()!=live_stage_bin():raise ValueError("unexpected prior floor stage")
    p.write_bytes(new);changes[name]=digest(new)
    for p in base.glob("*_manifest.json"):
        m=json.loads(p.read_text());dirty=False
        for n in changes:
            if n in m.get("files",{}):m["files"][n]=changes[n];dirty=True
        if dirty:p.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    with (fixture/"synthetic_title_live_sorted.id").open("xb") as f:f.write(MARKER)
    changes["synthetic_title_live_sorted.id"]=digest(MARKER)
    m={"schema":1,"synthetic":True,"goal":"original StageBin sort far red then near blue, BC2 alpha 8/15",
       "keys":KEYS,"colors_rgb565":COLORS,"translations":TRANSLATIONS,"stage1_offsets":OFFSETS,"files":changes}
    with (base/"synthetic_title_live_sorted_manifest.json").open("x") as f:f.write(json.dumps(m,indent=2,sort_keys=True)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
