#!/usr/bin/env python3
"""Verifica indipendente delle presentazioni stock dei loghi sintetici."""
import argparse
import re
from pathlib import Path
from verify_logo_frame import W,H,HEADER

STATES=(4,7,10,13,15)
def check(data,state,language,adx):
    if not data.startswith(HEADER) or len(data)!=len(HEADER)+W*H*3:
        raise ValueError("PPM dimension or length")
    body=memoryview(data)[len(HEADER):]
    fg=(255,0,0); bg=(0,0,0)
    if state==4: rect=(211,187,434,290);bg=(255,255,255)
    elif state==7:
        rect=((232,141,408,337),(239,141,401,336),(239,133,401,344))[adx]
    elif state==10: rect=(213,201,425,277);bg=(35,31,32)
    elif state==13:
        if not 0<=language<=5: raise ValueError("language")
        rect=(113,74,545,404) if language==0 else (94,52,537,411)
        fg=(0,0,255)
    elif state==15: rect=None
    else: raise ValueError("unknown logo state")
    checked=errors=0
    for y in range(H):
        for x in range(W):
            inner=rect is not None and rect[0]+4<=x<rect[2]-4 and rect[1]+4<=y<rect[3]-4
            edge=rect is not None and rect[0]-4<=x<rect[2]+4 and rect[1]-4<=y<rect[3]+4 and not inner
            if edge: continue
            rgb=body[(y*W+x)*3:(y*W+x+1)*3]
            expect=fg if inner else bg
            errors+=any(abs(a-b)>8 for a,b in zip(rgb,expect))
            checked+=1
    if errors or checked<=290000:raise ValueError(f"state{state} checked={checked} errors={errors}")
    return checked

def selftest():
    data=bytearray(W*H*3)
    assert check(HEADER+data,15,1,1)==W*H
    data[0]=255
    try: check(HEADER+data,15,1,1)
    except ValueError: pass
    else: raise AssertionError("incorrect terminal pixel accepted")
    # Legal blu: dati generati, nessuna immagine originale.
    data=bytearray(W*H*3)
    for y in range(52,411):
        for x in range(94,537): data[(y*W+x)*3+2]=255
    assert check(HEADER+data,13,1,1)>290000
    print("JET2_LOGO_HANDOFF_PPM_SELFTEST PASS")

def records(pattern,log):
    out={}
    for row in re.findall(pattern,log):
        key,*values=map(int,row);value=tuple(values)
        if key in out and out[key]!=value:raise ValueError("conflicting duplicate log")
        out[key]=value
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--selftest",action="store_true")
    p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path)
    a=p.parse_args()
    if a.selftest:selftest();return
    if not a.log or not a.dir:p.error("--log and --dir required")
    s=a.log.read_text(encoding="utf-8",errors="replace")
    state=records(r"JET2_LOGO_HANDOFF STATE (\d+) tick=(\d+)",s)
    if list(state)!=list(range(16)):raise ValueError("missing/skipped original state")
    ticks=[state[i][0] for i in range(16)]
    if not all(x<y for x,y in zip(ticks,ticks[1:])):raise ValueError("state chronology")
    for i in (1,4,7,10):
        if ticks[i+1]-ticks[i]!=121:raise ValueError("wrong sustained duration")
    if ticks[14]-ticks[13]!=721:raise ValueError("wrong legal duration")
    rows=records(r"JET2_LOGO_HANDOFF PIXELS state=(\d+) language=(\d+) adx=(\d+) serial=(\d+) checked=(\d+) errors=(\d+)",s)
    if list(rows)!=list(STATES):raise ValueError("missing/skipped actual milestone")
    last=0
    for n,(language,adx,serial,guest_n,errors) in rows.items():
        if errors or serial<=last:raise ValueError("guest pixels or chronology")
        count=check((a.dir/f"jet2_logo_state{n:02}.ppm").read_bytes(),n,language,adx)
        if count!=guest_n:raise ValueError("pixel count mismatch")
        last=serial
        print(f"JET2_LOGO_HANDOFF_PPM PASS state={n} checked={count} errors=0")
    sequence=list(dict.fromkeys(map(int,re.findall(r"JET2_LOGO_HANDOFF SEQUENCE (\d+)",s))))
    if sequence not in ([8,9,10,11],[9,10,11]):raise ValueError("wrong title handoff sequence")
    mgr=records(r"JET2_LOGO_HANDOFF MANAGER step=(\d+) tick=(\d+) titleOwned=0",s)
    if len(mgr)!=1 or next(iter(mgr)) not in (0x12,0x13) or next(iter(mgr.values()))[0]<=ticks[15]:
        raise ValueError("missing genuine manager transition")
    print("JET2_LOGO_HANDOFF_ORACLE PASS: states 0..15, stock sustained durations, actual title handoff")
if __name__=="__main__":main()
