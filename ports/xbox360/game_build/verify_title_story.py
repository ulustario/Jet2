#!/usr/bin/env python3
"""Oracolo indipendente del flusso New Game con asset/ADX esclusivamente sintetici."""
import argparse
import hashlib
import re
import tempfile
from pathlib import Path
import verify_title_menu_input as menu

SEQUENCE=re.compile(r"JET2_TITLE_STORY SEQUENCE state=(\d+) tick=(\d+)")
SELECT=re.compile(r"JET2_TITLE_STORY SELECT: native Start, state7 chosen=1, global New Game, silent ADX request30 frame=(\d+) timer=(\d+)")
WAIT=re.compile(r"JET2_TITLE_STORY WAIT: original CMD87 60 ticks tick=(\d+)")
EXIT=re.compile(r"JET2_TITLE_STORY EXIT: exact 60 ticks, CMD230 dispatched Exit254 state99 tick=(\d+)")
EXIT100=re.compile(r"JET2_TITLE_STORY EXIT100: original StartQuitExit tick=(\d+)")
MANAGER=re.compile(r"JET2_TITLE_STORY MANAGER_RETIRED: next original tick=(\d+)")
RETIRED=re.compile(r"JET2_TITLE_STORY MISSION_RETIRED: original EndQuitExit and resource release tick=(\d+)")
MILESTONES=("JET2_TITLE_STORY PRIME:","JET2_TITLE_STORY SELECT:","JET2_TITLE_STORY SELECT_RAW:","JET2_TITLE_STORY TITLE_AUDIO:","JET2_TITLE_STORY SELECT_RELEASE:","JET2_TITLE_STORY DEMO_RETIRED:","JET2_TITLE_STORY TITLE_RETIRED:","JET2_TITLE_STORY RESET:","JET2_TITLE_STORY PRESS:","JET2_TITLE_STORY SETUP2:","JET2_TITLE_STORY SETUP3:",
            "JET2_TITLE_STORY WAIT:","JET2_TITLE_STORY EXIT:","JET2_TITLE_STORY EXIT100:","JET2_TITLE_STORY MISSION_RETIRED:","JET2_TITLE_STORY MANAGER_RETIRED:","JET2_TITLE_STORY ADX RESULT:","JET2_TITLE_STORY PASS:","JET2_TITLE_STORY SHUTDOWN:")

def unique_match(lines,pattern):
    found=[tuple(map(int,m.groups())) for line in lines if (m:=pattern.search(line))]
    if len(found)!=1:raise ValueError(f"missing or repeated story sample {pattern.pattern}")
    return found[0]

def verify_sequence(lines,last_menu_frame):
    frame,timer=unique_match(lines,SELECT)
    if frame!=last_menu_frame+2 or timer<=60 or timer>180:raise ValueError("New Game did not precede the natural demo ending")
    for pattern in (r"JET2_TITLE_STORY PRIME: frame=71 packet=9 boundary=16 trackerStart=0 armed=4294967295",
                    r"JET2_TITLE_STORY SELECT_RAW: frame=72 packet=10 boundary=0 trackerStart=128 armed=4294967295",
                    r"JET2_TITLE_STORY SELECT_RELEASE: frame=73 packet=10 boundary=0 trackerStart=0 release=1"):
        unique_match(lines,re.compile(pattern))
    live,samples=unique_match(lines,re.compile(r"JET2_TITLE_STORY TITLE_AUDIO: continuous ticks=(\d+) rate=48000 samples=(\d+) before New Game"))
    cue,stat,previous=unique_match(lines,re.compile(r"JET2_TITLE_STORY ADX SAMPLE: request30 rate=48000 samples=(\d+) stat=(\d+) previous=(\d+)"))
    if live!=180-timer or samples<=0 or not (0<=previous<cue and 0<stat<5):raise ValueError("real ADX progress or title continuity")
    expected=(13,14,17,18,19,28,29,30,31,0)
    steps=[tuple(map(int,m.groups())) for line in lines if (m:=SEQUENCE.search(line))]
    states=tuple(s for s,_ in steps);ticks=[t for _,t in steps]
    if states!=expected or not ticks or ticks[0]!=1 or any(b<=a for a,b in zip(ticks,ticks[1:])):
        raise ValueError(f"unexpected original CActSequence chronology {steps}")
    state_tick=dict(steps)
    wait,=unique_match(lines,WAIT);ex,=unique_match(lines,EXIT);quit100,=unique_match(lines,EXIT100);gone,=unique_match(lines,RETIRED);manager,=unique_match(lines,MANAGER)
    if not (state_tick[30]<=wait and ex==wait+60 and quit100==ex+1 and gone==quit100+1 and manager==gone+1 and state_tick[31]==manager+1 and state_tick[0]==state_tick[31]+1):
        raise ValueError(f"bad original WAIT/exit ticks {wait,ex,quit100,gone}")
    order=[]
    for marker in MILESTONES:
        idx=[i for i,line in enumerate(lines) if marker in line]
        if len(idx)!=1:raise ValueError(f"missing or repeated milestone {marker}")
        order.append(idx[0])
    if order!=sorted(set(order)):raise ValueError("unexpected story marker order")
    if not any("JET2_TITLE_STORY ADX RESULT: decoded selected silent cue advanced" in line for line in lines):raise ValueError("selected ADX result missing")
    return steps

def verify_marks(fixture):
    base=fixture/"Media/Mark/PRESS";output=fixture/"save/cache/Media/Mark/DEFAULT"
    digests=[]
    for old,new,out in (("JSRF_TEXS_0.JTX","JSRF_TEXS_1.JTX","JSRF_TEXS0.JTX"),("JSRF_TEXSx0.JTX","JSRF_TEXSx1.JTX","JSRF_TEXS1.JTX")):
        prior=(base/old).read_bytes();want=(base/new).read_bytes();actual=(output/out).read_bytes()
        if len(want)!=0x100000 or len(prior)!=len(want) or actual!=want or prior==want:
            raise ValueError(f"actual chapter1 mark cache mismatch {out}")
        digests.append(hashlib.sha256(actual).hexdigest())
    if digests[0]==digests[1]:raise ValueError("chapter1 mark payloads alias")
    return digests

def selftest():
    lines=["JET2_TITLE_STORY PRIME: frame=71 packet=9 boundary=16 trackerStart=0 armed=4294967295",
           "JET2_TITLE_STORY SELECT: native Start, state7 chosen=1, global New Game, silent ADX request30 frame=72 timer=108",
           "JET2_TITLE_STORY SELECT_RAW: frame=72 packet=10 boundary=0 trackerStart=128 armed=4294967295",
           "JET2_TITLE_STORY TITLE_AUDIO: continuous ticks=72 rate=48000 samples=1000 before New Game",
           "JET2_TITLE_STORY SELECT_RELEASE: frame=73 packet=10 boundary=0 trackerStart=0 release=1",
           "JET2_TITLE_STORY ADX SAMPLE: request30 rate=48000 samples=100 stat=3 previous=50",
           "JET2_TITLE_STORY DEMO_RETIRED: proof"]
    states=(13,14,17,18,19,28,29,30,31,0);ticks=(1,2,3,4,5,6,7,8,84,85)
    lines += [f"JET2_TITLE_STORY SEQUENCE state={s} tick={t}" for s,t in zip(states,ticks)]
    lines += ["JET2_TITLE_STORY TITLE_RETIRED: proof","JET2_TITLE_STORY RESET: proof","JET2_TITLE_STORY PRESS: proof","JET2_TITLE_STORY SETUP2: proof","JET2_TITLE_STORY SETUP3: proof",
              "JET2_TITLE_STORY WAIT: original CMD87 60 ticks tick=20","JET2_TITLE_STORY EXIT: exact 60 ticks, CMD230 dispatched Exit254 state99 tick=80",
              "JET2_TITLE_STORY EXIT100: original StartQuitExit tick=81","JET2_TITLE_STORY MISSION_RETIRED: original EndQuitExit and resource release tick=82",
              "JET2_TITLE_STORY MANAGER_RETIRED: next original tick=83",
              "JET2_TITLE_STORY ADX RESULT: decoded selected silent cue advanced","JET2_TITLE_STORY PASS: proof","JET2_TITLE_STORY SHUTDOWN: proof"]
    verify_sequence(lines,70)
    for invalid in (lines[:-1], lines+[lines[0]], [s.replace("timer=108","timer=0") for s in lines], [s.replace("state=17 ","state=18 ") for s in lines], [s.replace("previous=50","previous=100") for s in lines], [s.replace("ticks=72 rate=48000","ticks=71 rate=48000") for s in lines], [s.replace("trackerStart=128","trackerStart=0") for s in lines],
                    [s.replace("state99 tick=80","state99 tick=79") for s in lines], [s.replace("resource release tick=82","resource release tick=83") for s in lines]):
        try:verify_sequence(invalid,70)
        except ValueError:continue
        raise AssertionError("accepted incorrect story sequence")
    with tempfile.TemporaryDirectory() as name:
        f=Path(name);src=f/"Media/Mark/PRESS";dst=f/"save/cache/Media/Mark/DEFAULT";src.mkdir(parents=True);dst.mkdir(parents=True)
        for i,(old,new,out) in enumerate((("JSRF_TEXS_0.JTX","JSRF_TEXS_1.JTX","JSRF_TEXS0.JTX"),("JSRF_TEXSx0.JTX","JSRF_TEXSx1.JTX","JSRF_TEXS1.JTX"))):
            (src/old).write_bytes(bytes([1+i])*0x100000);(src/new).write_bytes(bytes([3+i])*0x100000);(dst/out).write_bytes(bytes([3+i])*0x100000)
        verify_marks(f);(dst/"JSRF_TEXS0.JTX").write_bytes((src/"JSRF_TEXS_0.JTX").read_bytes())
        try:verify_marks(f)
        except ValueError:pass
        else:raise AssertionError("accepted unchanged chapter0 mark cache")
    print("JET2_TITLE_STORY_ORACLE_SELFTEST PASS")

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument("--selftest",action="store_true");ap.add_argument("--log",type=Path);ap.add_argument("--dir",type=Path);ap.add_argument("--fixture",type=Path);a=ap.parse_args()
    if a.selftest:selftest()
    else:
        if not a.log or not a.dir or not a.fixture:ap.error("--log, --dir and --fixture required")
        lines=a.log.read_text(encoding="utf-8",errors="replace").splitlines()
        rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir)
        steps=verify_sequence(lines,rows[-1][1]);digests=verify_marks(a.fixture)
        print(f"JET2_TITLE_STORY_ORACLE PASS: exact {len(steps)} sequence states, menu input/3 PPM, WAIT/exit ticks, chapter1 mark SHA256={','.join(digests)}")
