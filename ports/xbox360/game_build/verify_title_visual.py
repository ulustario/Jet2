#!/usr/bin/env python3
"""Oracle PPM indipendente per le due pose effettive del titolo sintetico."""
import argparse
import math
import re
from pathlib import Path
W,H=640,480
HEADER=b"P6\n640 480\n255\n"
GUARD=6

def bounds(phase):
    # Derivato dalla camera originale di CTitleScreen::SetView e dalla
    # quantizzazione di MUSASHI::Tan (16 unita'/voce, 4096 voci).
    # FOV=0xB6, eye=(32,-24,-3900), rettangolo x14..26, y-30..-18.
    table_index=(0xB6>>1)>>4
    pixels=320/math.tan(2*math.pi*table_index/4096)/3900
    shift=24*phase
    return tuple(round(v) for v in (320+(14+shift-32)*pixels,240-( -18+24)*pixels,
                                    320+(26+shift-32)*pixels,240-( -30+24)*pixels))

def check(data,phase):
    if not data.startswith(HEADER) or len(data)!=len(HEADER)+W*H*3:
        raise ValueError("PPM length or geometry")
    x0,y0,x1,y1=bounds(phase)
    body=memoryview(data)[len(HEADER):]
    checked=inside=errors=0
    for y in range(H):
        for x in range(W):
            inner=x0+GUARD<=x<x1-GUARD and y0+GUARD<=y<y1-GUARD
            edge=not inner and x0-GUARD<=x<x1+GUARD and y0-GUARD<=y<y1+GUARD
            if edge:continue
            r,g,b=body[(y*W+x)*3:(y*W+x+1)*3]
            color=r>=247 and g<=8 and b>=247
            errors+=color!=inner
            checked+=1
            inside+=inner
    if errors or checked<=290000 or inside<=13000:
        raise ValueError(f"phase={phase} checked={checked} inside={inside} errors={errors}")
    return checked,inside

def image(phase):
    data=bytearray(W*H*3)
    x0,y0,x1,y1=bounds(phase)
    for y in range(y0,y1):
        for x in range(x0,x1):
            data[(y*W+x)*3:(y*W+x+1)*3]=bytes((255,0,255))
    return HEADER+data

def selftest():
    assert bounds(0)==(127,176,256,304) and bounds(1)==(384,176,513,304)
    for phase in (0,1):
        p=image(phase);assert check(p,phase)==(301032,13572)
        negatives=(bytes(len(p)),image(1-phase),p[:-1])
        for bad in negatives:
            try:check(bad,phase)
            except ValueError:pass
            else:raise AssertionError("incorrect PPM accepted")
        p=bytearray(p);x0,y0,_,_=bounds(phase);p[len(HEADER)+((y0+GUARD)*W+x0+GUARD)*3]=0
        try:check(p,phase)
        except ValueError:pass
        else:raise AssertionError("bad interior pixel accepted")
    print("JET2_TITLE_VISUAL_PPM_SELFTEST PASS")

def records(pattern,log):
    out={}
    for row in re.findall(pattern,log):
        key,*values=map(int,row);value=tuple(values)
        if key in out and out[key]!=value:raise ValueError("conflicting duplicate marker")
        out[key]=value
    return out

def verify(log,directory):
    states=records(r"JET2_TITLE_VISUAL STATE (\d+) frame=(\d+)",log)
    if list(states)!=[0,1,2] or states[0][0]>1 or states[1]!=(61,) or states[2]!=(84,):
        raise ValueError("original state chronology")
    rows=records(r"JET2_TITLE_VISUAL PIXELS phase=(\d+) state=(\d+) anim=(\d+) frame=(\d+) serial=(\d+) checked=(\d+) inside=(\d+) errors=(\d+)",log)
    if list(rows)!=[0,1]:raise ValueError("missing actual title frame")
    last=0
    for phase,(state,anim,frame,serial,guest_n,guest_inner,errors) in rows.items():
        if errors or serial<=last or state!=phase+1 or (phase==0 and not(0<=anim<=5 and frame==61+anim)) or (phase==1 and not(anim==23 and 84<=frame<=120)):
            raise ValueError("guest marker values")
        suffix="end" if phase else "start"
        count,inside=check((directory/f"jet2_title_visual_{suffix}.ppm").read_bytes(),phase)
        if (count,inside)!=(guest_n,guest_inner):raise ValueError("guest oracle pixel count mismatch")
        last=serial
        print(f"JET2_TITLE_VISUAL_PPM PASS phase={phase} checked={count} inside={inside} errors=0")
    print("JET2_TITLE_VISUAL_ORACLE PASS: original animated title slot3, two real poses")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path)
    a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not a.log or not a.dir:p.error("--log and --dir required")
        verify(a.log.read_text(encoding="utf-8",errors="replace"),a.dir)
