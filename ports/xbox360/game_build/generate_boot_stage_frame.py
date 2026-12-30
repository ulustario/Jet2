#!/usr/bin/env python3
"""Genera due veri record stage texturizzati per il gate frame, nessun asset del gioco."""
import argparse, hashlib, json, struct
from pathlib import Path
from generate_boot_stage_visibility import generate as generate_visible
from generate_boot_mission import stage_modelset
MARKER=b"JET2_STAGE_FRAME_FIXTURE_V1\n"

def framed_model(index):
    # MDLB: un nodo, una mesh 0x112 nativa (XYZ/normal/UV), quattro
    # vertici e sei indici LE. Rettangoli baked come DrawStatic, che usa
    # le coordinate del mesh e non applica la traslazione StageObject.
    x0,x1=((-2.,-.5),(.5,2.))[index]
    verts=((x0,.75,0,0),(x0,-.75,0,1),(x1,-.75,1,1),(x1,.75,1,0))
    node,mesh,vertices=0x80,0x20,4*32
    offv=node+mesh;offi=offv+vertices
    data=bytearray(16+offi+12)
    struct.pack_into("<4sIII",data,0,b"MDLB",1,0,0)
    struct.pack_into("<I",data,16,node)
    struct.pack_into("<4f",data,16+0x10,(x0+x1)/2,0,0,1.1)
    # DrawMeshVisibleParts passa i primi tre float a TranslateCoord.
    # I vertici sono già in posizione: la traslazione del nodo deve essere nulla.
    struct.pack_into("<3f",data,16+0x20,0.,0.,0.)
    struct.pack_into("<8I",data,16+node,offv,4,0x112,32,offi,6,0,0)
    for i,(x,y,u,v) in enumerate(verts):
        struct.pack_into("<8f",data,16+offv+i*32,x,y,0,0,0,1,u,v)
    struct.pack_into("<6H",data,16+offi,0,1,2,0,2,3)
    return bytes(data)

def modelset(index):
    # CTextureSlots::ParseTextureList: size, record/key+desc+BC1, zero.
    key=0xD2000001+index
    color=(0xF800,0x07E0)[index]
    tex=bytearray(32)
    struct.pack_into("<I",tex,0,key)
    struct.pack_into("<H",tex,0x14,4)
    struct.pack_into("<I",tex,0x18,0x101)
    tex.extend(struct.pack("<HHI",color,0,0))
    data=framed_model(index)
    return struct.pack("<6I",1,index,len(data),2,1,key)+data+struct.pack("<2I",0,len(tex))+tex+struct.pack("<I",0)

def generate(base):
    generate_visible(base)
    fixture=base/"fixture"
    manifest_path=base/"synthetic_mission_manifest.json"
    manifest=json.loads(manifest_path.read_text())
    for i in range(2):
        name=f"Media/Stage/Stg01_{i:02}.dat"
        path=fixture/name
        if path.read_bytes()!=stage_modelset(i):raise ValueError("unexpected freshly generated stage modelset")
        payload=modelset(i)
        path.write_bytes(payload)
        manifest["files"][name]={"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
    with (fixture/"synthetic_stage_frame.id").open("xb") as f:f.write(MARKER)
    manifest["files"]["synthetic_stage_frame.id"]={"bytes":len(MARKER),"sha256":hashlib.sha256(MARKER).hexdigest()}
    manifest["goal"]="real CMission setup3 stage phase0, actual two loaded textured models, original swapDefault, two captures"
    manifest["frame_geometry"]={"extent":[640,480],"camera":[0,0,-4],"fov":0x4000,
        "regions":["visible","hidden"],"model_keys":[0xD2000001,0xD2000002],"rects":[[160,180,280,300],[360,180,480,300]]}
    manifest_path.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_STAGE_FRAME_FIXTURE",len(modelset(0)),len(modelset(1)))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path)
    generate(p.parse_args().out.resolve())
