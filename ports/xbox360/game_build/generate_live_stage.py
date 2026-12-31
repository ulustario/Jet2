#!/usr/bin/env python3
"""Variante soltanto sintetica per la camera reale del primo player story.

PlaceBehindPlayer usa eye (0,18,-38), target (0,14,0) relativi al
player; la vecchia fixture contiene regioni outer10/sub5 e rimarrebbe
invisibile. Espandiamo il volume artificiale, non il floor collision.
"""
import argparse
import struct
from pathlib import Path
from generate_boot_stage_floor import floor_stage_bin
from generate_boot_stage_visibility import volume

EXTENT=64
# Solo per la missione sintetica live: ribbon 0x2A, sun flare 0x400.
# Il livello di prova non ha effetti solari; questi restano da collaudare.
LIVE_MISSION_FLAGS5=0x42A


def live_stage_bin():
    data=bytearray(floor_stage_bin())
    visual=struct.unpack_from("<I",data,16)[0]
    region=visual+struct.unpack_from("<I",data,visual+4)[0]
    assert struct.unpack_from("<I",data,visual+8)[0]==1
    sub=visual+struct.unpack_from("<I",data,region+0x90)[0]
    assert struct.unpack_from("<I",data,region+0x94)[0]==1
    assert data[region:region+0x90]==volume(10)
    assert data[sub:sub+0x90]==volume(5)
    data[region:region+0x90]=volume(EXTENT)
    data[sub:sub+0x90]=volume(EXTENT)
    return bytes(data)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",type=Path,required=True)
    a=p.parse_args()
    with a.out.open("xb") as f:f.write(live_stage_bin())
