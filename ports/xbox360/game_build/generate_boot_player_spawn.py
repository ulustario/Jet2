#!/usr/bin/env python3
"""Genera dati sintetici per futura prova CMD73: non ricostruisce il personaggio originale."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_mission import identity
from generate_boot_character_script import (generate as generate_character, command_mission,
    flag, shared_bin, character_bin, player_dat, tables, MARKER as CHARACTER_MARKER)
from generate_boot_stage_floor import floor_stage_bin
from generate_boot_stage_visibility import visible_stage_bin
from generate_boot_sequence import section, texture

MARKER=b"JET2_PLAYER_SPAWN_FIXTURE_V1\n"
BONES=18
SLOT=4
FLAGS=tuple(range(0x1B0,0x1B8))
MOTION_INDICES=(0x4C,0x55,0x56,0x105)
def player_mission():
    # Mantiene le liste/regole del Mission.bin base, usa lo script stock.
    from generate_boot_mission import mission_bin
    out=bytearray(mission_bin())
    # Esclude le tre ribbon opzionali dal percorso di prova tramite flags stock.
    struct.pack_into("<I",out,0x14,0x2A)
    coord=len(out)
    out.extend(struct.pack("<II3f3i3f",0,0,1.0,0.0,-1.0,0,0,0,0.0,0.0,0.0))
    struct.pack_into("<II",out,0x3C,coord,1)
    a,b,c,d,e,f,g,h=FLAGS
    commands=[
      (45,[0],[flag(a,False)],[flag(a,True)]),
      (52,[0],[flag(a,True),flag(b,False)],[flag(b,True)]),
      (73,[SLOT,0,0,0,0,0],[flag(b,True),flag(c,False)],[flag(c,True)]),
      (87,[1],[flag(c,True),flag(d,False)],[flag(d,True)]),
      (77,[SLOT],[flag(d,True),flag(e,False)],[flag(e,True)]),
      (87,[1],[flag(e,True),flag(f,False)],[flag(f,True)]),
      (59,[0],[flag(f,True),flag(g,False)],[flag(g,True)]),
      (66,[0],[flag(g,True),flag(h,False)],[flag(h,True)]),
    ]
    base=len(out);out.extend(bytes(0x54*len(commands)))
    struct.pack_into("<II",out,0x184,base,len(commands))
    for i,(opcode,args,conditions,writes) in enumerate(commands):
        at=base+i*0x54
        for field,values in ((0,conditions),(8,writes)):
            offset=len(out);out.extend(struct.pack("<"+"I"*len(values),*values))
            struct.pack_into("<II",out,at+field,offset,len(values))
        struct.pack_into("<I",out,at+16,opcode)
        struct.pack_into("<"+"i"*len(args),out,at+20,*args)
    return bytes(out)
def pose_motion(index):
    # Fantasia meccanica: 18 nodi, due frame, T/R/S espliciti. Non è un'animazione JSRF.
    frames=2
    data=bytearray(8+BONES*16)
    struct.pack_into("<BBHI",data,0,0x15,BONES,frames,8)
    for i in range(BONES):
        t=len(data)
        y=0.125 if i else 0.0
        data.extend(struct.pack("<6f",0,y,0,0,y,0))
        rot=len(data)
        delta=(index%7+1)*32 if i==1 else 0
        data.extend(struct.pack("<6h",0,0,0,0,delta,0))
        scl=len(data)
        data.extend(struct.pack("<6f",1,1,1,1,1,1))
        struct.pack_into("<4I",data,8+i*16,0x15,t,rot,scl)
    return bytes(data)
def skeleton_model():
    # Ultimo nodo: mesh pesata, sorella della radice dello scheletro.
    nodes=BONES+1;mesh=nodes*0x80;verts=mesh+32;stride=48;idx=verts+3*stride
    data=bytearray(16+idx+6)
    data[:16]=struct.pack("<4sIII",b"MDLB",nodes,0,0)
    for i in range(nodes):
        at=16+i*0x80
        struct.pack_into("<4f",data,at+0x10,0,0,0,3.0)
        mat=identity()
        if 0<i<BONES:mat[13]=0.125
        struct.pack_into("<16f",data,at+0x20,*mat)
        if i<BONES-1:struct.pack_into("<I",data,at+0x60,(i+1)*0x80)
        if i==0:struct.pack_into("<I",data,at+0x64,BONES*0x80)
    struct.pack_into("<I",data,16+BONES*0x80,mesh)
    struct.pack_into("<8I",data,16+mesh,verts,3,0x1218,stride,idx,3,0,0)
    for i,(x,y,u,v) in enumerate(((-0.3,0,0,0),(0.3,0,1,0),(0,0.9,0.5,1))):
        struct.pack_into("<4fI7f",data,16+verts+i*stride,x,y,0,0.5,0x00000100,0,0,1,u,v,u,v)
    struct.pack_into("<3H",data,16+idx,0,1,2)
    return bytes(data)
def physical_stats(stamina):
    # Metriche inventate per un piccolo oggetto rigido, non parametri stock.
    data=bytearray(0x2D68+0x24)
    def f(at,x):struct.pack_into("<f",data,at,x)
    def u(at,x):struct.pack_into("<I",data,at,x)
    u(0,stamina);u(4,2);f(8,0.25);u(0xC,8);u(0x20,10)
    f(0x54,2.0);f(0x5C,0.5);u(0x60,10);f(0x64,1.0);f(0x6C,1.0)
    f(0x78,0.5);u(0x7C,1);f(0x80,1.0);f(0x84,0.03);f(0x88,0.03)
    for base in (0xA8,0x140):
        for at,val in ((0,0.25),(4,2.0),(8,1.0),(12,0.05),(16,2.5),(0x28,0.1),(0x34,0.1),
                       (0x44,0.1),(0x5C,1.0),(0x60,0.5),(0x64,1.0),(0x68,0.5),
                       (0x88,0.15),(0x8C,0.1),(0x90,0.1),(0x94,0.1)):f(base+at,val)
        for at,val in ((0x18,0x2000),(0x20,0x0800),(0x24,0x2000),(0x2C,0x0800),
                       (0x30,0x4000),(0x38,0x0200),(0x40,0x4000),(0x48,0x0200),
                       (0x58,0x4000),(0x7C,0x0800),(0x80,0x0200),(0x84,0x1000)):u(base+at,val)
    probes=[(0,0,0),(0,2,0),(0,-1,0),(0,0.7,0),(-0.25,0.6,0),(0.25,0.6,0),
            (0,0.5,-0.25),(0,0.5,0.25)]
    for i,p in enumerate(probes):struct.pack_into("<3f",data,0x1E0+12*i,*p)
    struct.pack_into("<II4f",data,0xB40,0x2D68,1,0,0.6,0,0.4)
    struct.pack_into("<7fII",data,0x2D68,0,0.6,0,0.4,0,0,0,0,0)
    # Part flags validi, nessuna cloth. I tre modelli supplementari sono
    # indipendenti ed esplicitamente registrati per indici1,5,9.
    for i in range(500):struct.pack_into("<4B",data,0xB58+4*i,1,5,9,0)
    for i in range(21):
        # I punti 15/16 e 17/18 devono avere distanza positiva per ribbons.
        struct.pack_into("<3fI",data,0x1328+16*i,(i%3-1)*0.1,0.1,(i%2)*0.1,i%BONES)
    return bytes(data)
def full_shared():
    motions=[None]*(max(MOTION_INDICES)+1)
    for index in MOTION_INDICES:motions[index]=pose_motion(index)
    return section([section([physical_stats(101)]),section(motions),None,section([tables()])],b"MULT")
def full_character():
    return section([section([physical_stats(137)]),None,None,None],b"MULT")
def full_dat():
    key=0xD1000001+19
    key_list=struct.pack("<II",1,key)
    keys=[None]*10;models=[None]*10
    for i in (0,1,5,9):keys[i]=key_list;models[i]=skeleton_model()
    return section([section(keys),section(models),None,None,None,None,None,None,
                    section([texture(19)]),section([texture(20)])],b"MULT")
def misc_files():
    return section([None,None],b"MULT"),section([section([None,None,texture(21)])]+[None]*7,b"MULT")
def generate(base):
    generate_character(base)
    fixture=base/"fixture"
    replacements={
      "Media/Mission/mssn0304.bin":(command_mission(),player_mission()),
      "Media/Stage/Stg01_.bin":(visible_stage_bin(),floor_stage_bin()),
      "Media/Player/NSizeCom.bin":(shared_bin(),full_shared()),
      "Media/Player/Beat.bin":(character_bin(),full_character()),
      "Media/Player/Beat.dat":(player_dat(),full_dat()),
    }
    files={}
    for name,(expected,payload) in replacements.items():
        path=fixture/name
        if path.read_bytes()!=expected:raise ValueError("unexpected freshly generated fixture: "+name)
        path.write_bytes(payload);files[name]=payload
    mb,md=misc_files()
    for name,payload in (("Media/Misc/Misc.bin",mb),("Media/Misc/Misc.dat",md),("synthetic_player_spawn.id",MARKER)):
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
        files[name]=payload
    mf=base/"synthetic_mission_manifest.json"
    manifest=json.loads(mf.read_text())
    # La variante CMD73 sostituisce lo script CMD45/87/59. Impedisce al test
    # precedente di accettare per errore una missione con otto comandi.
    old_marker="synthetic_character_script.id"
    if (fixture/old_marker).read_bytes()!=CHARACTER_MARKER:
        raise ValueError("marker dello script base inatteso")
    (fixture/old_marker).unlink()
    del manifest["files"][old_marker]
    manifest["character_script"]["mission_flags"]=FLAGS
    manifest["goal"]="CMD73: risorse sintetiche per spawn, rimozione e rilascio"
    manifest["player_spawn"]={"slot":SLOT,"bones":BONES,"motion_file_indices":MOTION_INDICES,"flags":FLAGS}
    for name,payload in files.items():manifest["files"][name]={"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()}
    mf.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_PLAYER_SPAWN_FIXTURE",sum(map(len,files.values())))
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out",required=True,type=Path)
    generate(parser.parse_args().out.resolve())
