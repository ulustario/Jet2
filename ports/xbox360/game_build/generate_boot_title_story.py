#!/usr/bin/env python3
"""Fixture nuova partita sintetica; nessun asset commerciale e solo silenzio."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from generate_boot_title_menu_input import generate as generate_menu
from generate_boot_title_demo_entry import adx_diagnostic_silence
from generate_boot_mission import mission_bin,mission_dat,mark_pixels
from generate_boot_character_script import flag

MARKER=b"JET2_TITLE_STORY_FIXTURE_V1\n"
WAIT_FLAG=0x1B1

def story_mission():
    out=bytearray(mission_bin())
    # Stage 10: stessa geometria di prova già attraversata dalla demo.
    struct.pack_into("<I",out,0,0x10000)
    def command(header,opcode,arg,conditions,writes):
        at=len(out);out.extend(bytes(0x54))
        struct.pack_into("<II",out,header,at,1)
        for field,values in ((0,conditions),(8,writes)):
            if values:
                offset=len(out);out.extend(struct.pack("<"+"I"*len(values),*values))
                struct.pack_into("<II",out,at+field,offset,len(values))
        struct.pack_into("<ii",out,at+16,opcode,arg)
    # RunCmds: nonblocking WAIT scrive flag dopo 60 tick; il blocking
    # EXITMISSION usa l'indice 0 della distinta tabella MissionExit.
    condition=flag(WAIT_FLAG,False); done=flag(WAIT_FLAG,True)
    command(0x184,87,1,[condition],[done])
    command(0x18C,230,0,[done],[])
    at=len(out);out.extend(struct.pack("<17I",254,*([0]*16)))
    struct.pack_into("<II",out,0x194,at,1)
    return bytes(out)

def generate(base):
    generate_menu(base)
    fixture=base/"fixture"
    files={"synthetic_title_story.id":MARKER,
           "Media/Mission/mssn0101.bin":story_mission(),
           "Media/Mission/mssn0101.dat":mission_dat(),
           "Media/Mark/PRESS/JSRF_TEXS_1.JTX":mark_pixels(0x001F),
           "Media/Mark/PRESS/JSRF_TEXSx1.JTX":mark_pixels(0xFFE0),
           "Media/Z_ADX/BGM/g_park.adx":adx_diagnostic_silence(2880000)}
    for name,payload in files.items():
        path=fixture/name;path.parent.mkdir(parents=True,exist_ok=True)
        with path.open("xb") as f:f.write(payload)
    for n in ("JSRF_TEXS0.JTX","JSRF_TEXS1.JTX"):
        assert not (fixture/"save/cache/Media/Mark/DEFAULT"/n).exists()
    manifest={"schema":1,"synthetic":True,"goal":"new game selection, original chapter1 mission01, 60 tick script and quit",
              "mission_id":0x10001,"stage_id":0x10000,"chapter":1,"wait_flag":WAIT_FLAG,"wait_ticks":60,
              "mark_colors_rgb565":[0x001F,0xFFE0],"exit_opcode":254,
              "files":{name:{"bytes":len(payload),"sha256":hashlib.sha256(payload).hexdigest()} for name,payload in files.items()}}
    with (base/"synthetic_title_story_manifest.json").open("x",encoding="utf-8") as f:
        f.write(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print("JET2_TITLE_STORY_FIXTURE",sum(map(len,files.values())))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out",required=True,type=Path)
    generate(p.parse_args().out.resolve())
