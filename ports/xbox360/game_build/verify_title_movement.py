#!/usr/bin/env python3
"""Oracolo indipendente dei 20 campioni guest (nessuna simulazione sostitutiva)."""
import argparse
import re
from pathlib import Path

PATTERN=re.compile(
    r"JET2_TITLE_MOVEMENT SAMPLE phase=(\d+) tick=(\d+) frame=(\d+) input=(\d+) "
    r"speed=(-?\d+) x=(-?\d+) y=(-?\d+) z=(-?\d+) ground=([01]) animation=(\d+)"
)
# PlayerParams.cpp g_defaultStats.move[0], e PlayerSkate.cpp ApproachTargetSpeed.
# Angolo zero, piano y=0, step 60 Hz. La fixture usa solo mezzo stick.
FLAT=1.6203704
ACCEL=0.11574074
MAX=2.3148148
MAG=0x7fff

def expected_curve():
    speed=0.0
    z=-1.0
    for phase,count in ((0,8),(1,12)):
        target=FLAT*(MAG/65535 if phase==0 else 0)
        for tick in range(1,count+1):
            speed+=(target-speed)*ACCEL/MAX
            if target==0 and abs(speed)<ACCEL:
                speed=0.0
            z+=speed
            yield phase,tick,speed,z

def verify(lines):
    # Il log deve contenere campioni autentici; la procedura chiamante richiede
    # anche exit guest zero, lifecycle e gli oracoli precedenti sullo stesso XEX.
    samples=[tuple(map(int,m.groups())) for line in lines if (m:=PATTERN.search(line))]
    if len(samples)!=20:raise ValueError(f"expected exactly 20 samples, got {len(samples)}")
    prev_frame=-1
    contacts=[0,0]
    for sample,truth in zip(samples,expected_curve()):
        phase,tick,frame,raw,speed,x,y,z,ground,anim=sample
        p,t,expected_speed,expected_z=truth
        if (phase,tick)!=(p,t) or frame<=prev_frame:
            raise ValueError(f"wrong sample order/frame {sample}")
        if raw!=(0 if phase else MAG):
            raise ValueError(f"wrong raw replay input {sample}")
        # Tolleranze limitate a quantizzazione e collisione del pavimento:
        # errore 2.5e-3 su speed, 3e-2 su accumulo Z.
        if abs(speed/1e6-expected_speed)>0.0025 or abs(z/1e6-expected_z)>0.03:
            raise ValueError(f"trajectory mismatch {sample}; expected v={expected_speed:.6f},z={expected_z:.6f}")
        if abs(x/1e6-1)>0.02 or abs(y/1e6)>0.02:
            raise ValueError(f"lateral/vertical drift {sample}")
        if phase==0 and anim!=7 or phase==1 and speed>1000 and anim!=4:
            raise ValueError(f"unexpected skate/coast animation {sample}")
        contacts[phase]+=ground
        prev_frame=frame
    if min(contacts)<1:raise ValueError("no actual floor contact in one of the input phases")
    return samples,contacts

def selftest():
    valid=[f"JET2_TITLE_MOVEMENT SAMPLE phase={p} tick={t} frame={i+1} input={0 if p else MAG} "
           f"speed={round(v*1e6)} x=1000000 y=0 z={round(z*1e6)} ground=1 animation={4 if p else 7}"
           for i,(p,t,v,z) in enumerate(expected_curve())]
    verify(valid)
    invalid=[valid[:-1],valid[::-1],valid[:2]+[valid[2].replace("input=32767","input=0")]+valid[3:],
             [re.sub(r"speed=-?\d+","speed=0",x) for x in valid],
             [re.sub(r"z=-?\d+","z=-1000000",x) for x in valid],
             [x.replace("ground=1","ground=0") for x in valid]]
    for lines in invalid:
        try:verify(lines)
        except ValueError:continue
        raise AssertionError("oracle accepted invalid trajectory")
    print("JET2_TITLE_MOVEMENT_ORACLE_SELFTEST PASS")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--log",type=Path)
    p.add_argument("--selftest",action="store_true")
    args=p.parse_args()
    if args.selftest:selftest()
    else:
        if not args.log:p.error("--log is required unless --selftest")
        samples,contacts=verify(args.log.read_text(encoding="utf-8",errors="replace").splitlines())
        print(f"JET2_TITLE_MOVEMENT_ORACLE PASS ticks={len(samples)} ground={contacts} "
              f"peak_speed={samples[7][4]} end_speed={samples[-1][4]} end_z={samples[-1][7]}")
