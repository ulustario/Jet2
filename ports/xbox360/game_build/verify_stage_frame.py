#!/usr/bin/env python3
"""Independent 640x480 stage-frame PPM check, original generated rectangles."""
from pathlib import Path
import sys
W,H=640,480
def verify(path,visible):
    header=b"P6\n640 480\n255\n"
    ppm=Path(path).read_bytes()
    if not ppm.startswith(header) or len(ppm)!=len(header)+W*H*3:
        raise ValueError(f"{path}: malformed PPM")
    px=ppm[len(header):]
    checked=errors=0
    for y in range(H):
        for x in range(W):
            left=164<=x<276 and 184<=y<296
            right=364<=x<476 and 184<=y<296
            edge=((156<=x<284 or 356<=x<484) and 176<=y<304 and not(left or right))
            if visible and edge:continue
            rgb=(255,0,0) if visible and left else (0,255,0) if visible and right else (0,0,0)
            n=3*(y*W+x)
            checked+=1
            if any(abs(a-b)>8 for a,b in zip(px[n:n+3],rgb)):errors+=1
    print(f"JET2_STAGE_FRAME_HOST_PPM visible={int(visible)} checked={checked} errors={errors}")
    return errors==0
if __name__=="__main__":
    if len(sys.argv)!=3:raise SystemExit("usage: verify_stage_frame.py visible.ppm hidden.ppm")
    a=verify(sys.argv[1],True);b=verify(sys.argv[2],False)
    sys.exit(0 if a and b else 1)
