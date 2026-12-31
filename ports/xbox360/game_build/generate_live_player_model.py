#!/usr/bin/env python3
"""Modelli sintetici per la futura prima missione con camera/player attivi.

Il modello replay precedente non era visibile. Non cambiarlo: CPlayer::
DrawPlayer/SetModelColour e CLayeredModel::DrawPartsByMaterial richiedono
un indice materiale reale. Questa variante conserva ossa, pesi, mesh,
indici e texture originali della fixture artificiale, ma crea un materiale
neutro esplicito per ciascuna delle cinque mesh pesate.
"""
import argparse
import struct
from pathlib import Path
from generate_boot_player_spawn import BONES, skeleton_model
from generate_boot_sequence import section, texture

SLOTS=(0,1,2,5,9) # Blink() originale seleziona 2 nei frame 0..5 e 21..25
KEY=0xD1000014
# PackedMaterial: diffuse, specular, ambient, emissive, power.
# Specular RGB FFFFFF è il sentinel originale per layeredShaders[0][8]
# e pixelShaders[5]. Opaque white mantiene il tint stock del player.
MATERIAL=struct.pack("<4If",0xFFFFFFFF,0x00FFFFFF,0x00FFFFFF,0,1.0)


def material_safe_skeleton_model():
    data=bytearray(skeleton_model())
    mesh_node=16+BONES*0x80
    assert struct.unpack_from("<I",data,mesh_node+4)[0]==0
    assert struct.unpack_from("<I",data,mesh_node+0x6C)[0]==0
    pad=(-(len(data)-16))%4
    data.extend(bytes(pad))
    offset=len(data)-16
    data.extend(MATERIAL)
    struct.pack_into("<I",data,mesh_node+4,offset)
    struct.pack_into("<I",data,mesh_node+0x6C,1)
    return bytes(data)


def live_player_dat():
    # Lo stesso layout e le stesse chiavi della fixture CMD73 precedente.
    # Niente shader, musica, modelli o immagini di JSRF nei dati generati.
    model=material_safe_skeleton_model()
    key_list=struct.pack("<II",1,KEY)
    keys=[None]*10;models=[None]*10
    for i in SLOTS:
        keys[i]=key_list;models[i]=model
    return section([section(keys),section(models),None,None,None,None,None,None,
                    section([texture(19)]),section([texture(20)])],b"MULT")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",type=Path,required=True)
    args=p.parse_args()
    with args.out.open("xb") as f:f.write(live_player_dat())
