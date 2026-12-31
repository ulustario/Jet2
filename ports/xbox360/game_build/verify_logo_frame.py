#!/usr/bin/env python3
"""Oracolo PPM indipendente per i due frame del vero scheduler."""
import argparse
import re
from pathlib import Path

W,H=640,480
HEADER=b"P6\n640 480\n255\n"
def check(data,alpha,ja):
    if not data.startswith(HEADER) or len(data)!=len(HEADER)+W*H*3:
        raise ValueError("PPM dimension or length")
    body=memoryview(data)[len(HEADER):]
    right,top,bottom=(476,163,318) if ja else (478,165,311)
    errors=checked=0
    for y in range(H):
        for x in range(W):
            inner=164<=x<right-4 and top+4<=y<bottom-4
            guard=156<=x<right+4 and top-4<=y<bottom+4 and not inner
            if guard: continue
            r,g,b=body[(y*W+x)*3:(y*W+x+1)*3]
            checked+=1
            if abs(r-(255-alpha if inner else 0))>8 or g>8 or b>8: errors+=1
    if errors or checked<=290000:
        raise ValueError(f"PPM oracle checked={checked} errors={errors}")
    return checked

def selftest():
    data=bytearray(W*H*3)
    for y in range(165,311):
        for x in range(160,478):
            data[(y*W+x)*3]=127
    assert check(HEADER+data,128,False)>290000
    data[3*(200*W+200)]=0
    try: check(HEADER+data,128,False)
    except ValueError: pass
    else: raise AssertionError("incorrect pixel accepted")
    print("JET2_LOGO_PPM_SELFTEST PASS")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--log",type=Path)
    p.add_argument("--dir",type=Path)
    p.add_argument("--selftest",action="store_true")
    mode=p.add_mutually_exclusive_group()
    mode.add_argument("--midfade-only",action="store_true")
    mode.add_argument("--cold-cache",action="store_true")
    args=p.parse_args()
    if args.selftest: selftest(); return
    if not args.log or not args.dir: p.error("--log and --dir required")
    s=args.log.read_text(encoding="utf-8",errors="replace")
    matches=re.findall(r"JET2_LOGO_FRAME PIXELS (fade|sustained|stable) alpha=(\d+) ja=([01]) serial=(\d+) checked=(\d+) errors=(\d+)",s)
    # DbgPrint and stdout can repeat the identical row.
    records={}
    for name,*values in matches:
        values=tuple(map(int,values))
        if name in records and records[name]!=values: raise ValueError("conflicting guest observations")
        records[name]=values
    required={"fade"} if args.midfade_only else {"fade","sustained"}
    if args.cold_cache: required.add("stable")
    if set(records)!=required: raise ValueError("missing or unexpected genuine fade/sustained observations")
    a,j,serial,n,e=records["fade"]
    if not (96<=a<=160 and serial>0 and e==0): raise ValueError("wrong fade")
    if not args.midfade_only:
        b,k,serial2,n2,e2=records["sustained"]
        if not (b==0 and j==k and serial<serial2 and e2==0):
            raise ValueError("wrong chronology / fade")
    if args.cold_cache:
        c,l,serial3,n3,e3=records["stable"]
        if c or l!=j or serial3<=serial2 or e3:
            raise ValueError("stable repeated frame chronology")
    for mode,(alpha,ja,_,guest_n,_) in records.items():
        n=check((args.dir/f"jet2_logo_{mode}.ppm").read_bytes(),alpha,bool(ja))
        if n!=guest_n: raise ValueError("guest/host pixel count mismatch")
        print(f"JET2_LOGO_PPM PASS {mode} checked={n} errors=0")
if __name__=="__main__": main()
