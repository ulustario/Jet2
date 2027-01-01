#!/usr/bin/env python3
"""Variante della prima camera live, soltanto geometria/mark sintetici."""
import argparse,hashlib,json
from pathlib import Path
from generate_boot_title_live_story import generate as generate_live
from generate_live_player_model import live_player_dat
from generate_live_player_visual import live_visual_player_dat,live_visual_mark
from generate_boot_mission import mark_pixels

MARKER=b"JET2_TITLE_LIVE_VISUAL_FIXTURE_V1\n"
def digest(b):return {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest()}
def generate(base):
    generate_live(base)
    fixture=base/"fixture"
    changes={"Media/Player/Yoyo.dat":(live_player_dat(),live_visual_player_dat()),
             "Media/Mark/PRESS/JSRF_TEXS_1.JTX":(mark_pixels(0x001F),live_visual_mark())}
    files={}
    for name,(expected,payload) in changes.items():
        p=fixture/name
        if p.read_bytes()!=expected:raise ValueError("unexpected prior fixture: "+name)
        p.write_bytes(payload);files[name]=digest(payload)
    for p in base.glob("*_manifest.json"):
        m=json.loads(p.read_text());dirty=False
        for n in changes:
            if n in m.get("files",{}):m["files"][n]=files[n];dirty=True
        if "mark_colors_rgb565" in m:
            assert m["mark_colors_rgb565"]==[0x001F,0xFFE0]
            m["mark_colors_rgb565"][0]=0xF81F;dirty=True
        if dirty:p.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    with (fixture/"synthetic_title_live_visual.id").open("xb") as f:f.write(MARKER)
    files["synthetic_title_live_visual.id"]=digest(MARKER)
    m={"schema":1,"synthetic":True,"goal":"real stock weighted draw and actual projected pixels","files":files}
    with (base/"synthetic_title_live_visual_manifest.json").open("x") as f:f.write(json.dumps(m,indent=2,sort_keys=True)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
