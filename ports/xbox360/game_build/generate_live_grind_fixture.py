#!/usr/bin/env python3
"""Solo geometria e pose artificiali per futura prova grind originale."""
import argparse
from pathlib import Path
import struct
from generate_live_stage import live_stage_bin
from generate_boot_player_spawn import MOTION_INDICES, physical_stats, pose_motion
from generate_boot_title_movement import ADDITIONAL_MOTIONS
from generate_boot_character_script import tables
from generate_boot_sequence import section

RAIL_POINTS=((1.0,0.5,0.5),(1.0,0.5,4.0),(1.0,0.5,7.0))
LONG_RAIL_POINTS=((1.0,0.5,0.5),(1.0,0.5,24.0),(1.0,0.5,55.0))
GRIND_MOTIONS=(0xD9,0xDA,0xDB,0xDC,0xE0,0xE1,0xE2,0xE3)


def grind_stage_bin(points=RAIL_POINTS):
    assert points in (RAIL_POINTS,LONG_RAIL_POINTS)
    old=live_stage_bin()
    r,limit,v=struct.unpack_from('<3I',old,8)
    assert limit==4+0x400*8 and v==r+limit
    assert old[r:v]==struct.pack('<I',4)+bytes(0x400*8)
    # Tutto il rail e' nella cella 0: x e z positivi, <128.
    items,path,nodes=limit,limit+4,limit+4+0x24
    rail=bytearray(old[r:v])
    struct.pack_into('<II',rail,4,items,1)
    rail.extend(struct.pack('<I',path))
    rail.extend(struct.pack('<3I6f',nodes,len(points),0,*points[0],*points[-1]))
    for p in points:rail.extend(struct.pack('<6f',*p,0.0,1.0,0.0))
    out=bytearray(old[:r]+rail+old[v:])
    struct.pack_into('<II',out,12,len(rail),r+len(rail))
    return bytes(out)


def grind_tables():
    out=bytearray(tables())
    # Stati stock 0x48 e 0x4C, righe 30/31. Distinti per verificare la selezione.
    for row,forward,back in ((30,0.25,0.375),(31,0.5,0.625)):
        for col,val in ((2,forward),(5,forward+0.75),(8,back),(11,back+1.0)):
            struct.pack_into('<f',out,0x300+row*0x30+col*4,val)
    return bytes(out)


def grind_shared_bin():
    indices=sorted(set(MOTION_INDICES+ADDITIONAL_MOTIONS+GRIND_MOTIONS))
    motions=[None]*(max(indices)+1)
    for index in indices:motions[index]=pose_motion(index)
    return section([section([physical_stats(101)]),section(motions),None,section([grind_tables()])],b'MULT')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',required=True,type=Path);a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    for name,payload in (('stage.bin',grind_stage_bin()),('shared.bin',grind_shared_bin())):
        with (a.out/name).open('xb') as f:f.write(payload)
