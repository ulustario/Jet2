#!/usr/bin/env python3
"""Variante grafica live, indipendente dalle fixture story e movimento."""
import struct
from generate_live_player_model import material_safe_skeleton_model, SLOTS, KEY
from generate_boot_player_spawn import BONES
from generate_boot_sequence import section, texture
from generate_boot_mission import mark_pixels

# Triangolo inventato, entro la sfera originale della fixture (raggio 3).
# Stesso winding 0,1,2: con yaw stock +0x8000, la faccia guarda la camera.
POSITIONS=((-1.5,0.2,0.0),(1.5,0.2,0.0),(0.0,2.4,0.0))
MARK_RGB565=0xF81F # magenta, nessuna grafica proprietaria


def live_visual_model():
    out=bytearray(material_safe_skeleton_model())
    mesh=struct.unpack_from('<I',out,16+BONES*0x80)[0]
    verts,count,flags,stride,idx,indices=struct.unpack_from('<6I',out,16+mesh)
    assert (count,flags,stride,indices)==(3,0x1218,48,3)
    assert struct.unpack_from('<3H',out,16+idx)==(0,1,2)
    for i,xyz in enumerate(POSITIONS):
        assert sum(v*v for v in xyz)<9.0
        struct.pack_into('<3f',out,16+verts+i*stride,*xyz)
    return bytes(out)


def live_visual_player_dat():
    keys=[None]*10; models=[None]*10
    for i in SLOTS:
        keys[i]=struct.pack('<II',1,KEY);models[i]=live_visual_model()
    return section([section(keys),section(models),None,None,None,None,None,None,
                    section([texture(19)]),section([texture(20)])],b'MULT')


def live_visual_mark():
    # VS08 oD1 alpha=1, PS5 usa alpha t2: così l'RGB e' quello del
    # vero slot 0x102, importato con il caricatore JTX di chapter1.
    return mark_pixels(MARK_RGB565)
