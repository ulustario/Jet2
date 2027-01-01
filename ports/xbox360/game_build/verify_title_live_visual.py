#!/usr/bin/env python3
"""Oracolo indipendente dei pixel del player originale, nessun asset reale."""
import argparse,math,re
from pathlib import Path
import verify_title_live_story as live
import verify_title_story as story
import verify_title_menu_input as menu
W,H=640,480
HEADER=b"P6\n640 480\n255\n"
FLOAT=r"(-?\d+(?:\.\d+)?)"
PROJ=re.compile(r"JET2_LIVE_PLAYER_VISUAL projected="+r"\("+FLOAT+","+FLOAT+r"\)"+r"\("+FLOAT+","+FLOAT+r"\)"+r"\("+FLOAT+","+FLOAT+r"\)"+r" interior=(\d+) errors=(\d+) mark=(\d+) outside=(\d+)")
CAP=re.compile(r"JET2_LIVE_VISUAL CAPTURE: actual original frame=(\d+) serial=(\d+)")
VISUAL_BEGIN=re.compile(r"JET2_LIVE_VISUAL TRACE_BEGIN: original camera RunFrame frame=(\d+)")
VISUAL_END=re.compile(r"JET2_LIVE_VISUAL TRACE_END: original camera RunFrame frame=(\d+) after=(\d+) serial=(\d+)")
VISUAL_DRAW=re.compile(live.DRAW.pattern.replace("JET2_TITLE_LIVE","JET2_LIVE_VISUAL"))
FIRST=re.compile(r"JET2_LIVE_VISUAL FIRST_FADE global=([0-9a-f]{8}) over=([01]) camera=([0-9a-f]{8}) frame=(\d+)")
CLEAR=re.compile(r"JET2_LIVE_VISUAL CLEAR_FADE global=00000000 over=1 camera=00000000 frame=(\d+) actor=(\d+)")
VERT=re.compile(r"JET2_TITLE_TRACE V(\d+) xyz="+FLOAT+","+FLOAT+","+FLOAT+r" cpu="+FLOAT+","+FLOAT+","+FLOAT+","+FLOAT)
def edge(a,b,p):return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])
def mask(data,tri):
    if not data.startswith(HEADER) or len(data)!=len(HEADER)+W*H*3 or edge(tri[0],tri[1],tri[2])<=0:raise ValueError("PPM geometry or winding")
    lengths=[math.dist(tri[i],tri[(i+1)%3]) for i in range(3)]
    if min(lengths)<1:raise ValueError("degenerate body")
    inside=errors=marked=outside=0;pixels=memoryview(data)[len(HEADER):]
    for y in range(H):
        for x in range(W):
            p=(x+.5,y+.5);ds=[edge(tri[i],tri[(i+1)%3],p)/lengths[i] for i in range(3)]
            r,g,b=pixels[3*(y*W+x):3*(y*W+x+1)];mark=r>=247 and g<=8 and b>=247
            if min(ds)>=2:inside+=1;errors+=not mark
            if mark:marked+=1;outside+=min(ds)<-2
    if inside<16 or errors or outside or marked<inside:raise ValueError(f"body pixels {inside=} {errors=} {marked=} {outside=}")
    return inside,errors,marked,outside
def split_trace(lines):
    # Separare la vera traccia iniziale B55 da quella grafica successiva,
    # applicando a entrambe lo stesso oracolo GPU originale, senza riparare log.
    def unique(pattern):
        hits=[(i,m.groups()) for i,x in enumerate(lines) if (m:=pattern.search(x))]
        if len(hits)!=1:raise ValueError("missing/duplicate actual visual trace")
        return hits[0]
    b,bv=unique(VISUAL_BEGIN);e,ev=unique(VISUAL_END);d,dv=unique(VISUAL_DRAW)
    if not b<e<d or bv[0]!=ev[0] or dv[1:]!=ev:raise ValueError("visual trace chronology")
    initial=lines[:b]+lines[e+1:d]+lines[d+1:]
    late=[x.replace("JET2_LIVE_VISUAL TRACE_","JET2_TITLE_LIVE TRACE_") for x in lines[b:e+1]]
    late.append(lines[d].replace("JET2_LIVE_VISUAL DRAW:","JET2_TITLE_LIVE DRAW:"))
    return initial,late
def visual(lines,native,data):
    caps=[tuple(map(int,m.groups())) for x in lines if (m:=CAP.search(x))]
    if len(caps)!=1:raise ValueError("missing actual capture")
    frame,serial=caps[0]
    draws=[tuple(map(int,m.groups())) for x in lines if (m:=VISUAL_DRAW.search(x))]
    initial=[tuple(map(int,m.groups())) for x in lines if (m:=live.DRAW.search(x))]
    if len(draws)!=1 or draws[0][1:]!=(frame,frame+1,serial) or len(initial)!=1 or initial[0][1]>=frame:raise ValueError("wrong original capture serial")
    for pattern in (FIRST,CLEAR,CAP,PROJ,VISUAL_DRAW):
        raw=[m.groups() for x in lines if (m:=pattern.search(x))]
        other=[m.groups() for x in native if (m:=pattern.search(x))]
        if len(raw)!=1 or raw!=other:raise ValueError("missing/inconsistent stock fade/capture marker")
    packed,over,camera,first=[m.groups() for x in lines if (m:=FIRST.search(x))][0]
    clear,actor=[tuple(map(int,m.groups())) for x in lines if (m:=CLEAR.search(x))][0]
    if int(first)!=initial[0][1] or int(packed,16)&0xffffff or clear!=frame or not 1<=actor<=60:raise ValueError("invalid natural stock fade sequence")
    rows=[m.groups() for x in lines if (m:=PROJ.search(x))]
    if len(rows)!=1:raise ValueError("missing independent projection")
    tri=[tuple(map(float,rows[0][2*i:2*i+2])) for i in range(3)];counts=tuple(map(int,rows[0][6:]))
    # Real CPU interpreter trace of original VS08, not a reconstruction from PPM.
    expected=[(-1.5,.2,0),(1.5,.2,0),(0,2.4,0)]
    bodies=[];active=None
    for x in native:
        if (m:=live.SHADERS.search(x)):
            if active is not None and len(active)!=3:raise ValueError("partial real vertex trace")
            active=None
            if int(m[1])==frame and m[4].lower()=="8e83aa3e7e19bdbb" and m[5].lower()=="dddd88f1dee35387":
                active=[];bodies.append(active)
        elif active is not None and (m:=VERT.search(x)):
            i=int(m[1]);v=tuple(map(float,m.groups()[1:]))
            if i!=len(active) or math.dist(v[:3],expected[i])>1e-4 or v[6]<=0:raise ValueError("wrong real body input")
            active.append(v[3:5])
    if len(bodies)!=4 or any(len(b)!=3 for b in bodies):raise ValueError("missing real body parts")
    if any(math.dist(v,tri[i])>.15 for body in bodies for i,v in enumerate(body)):raise ValueError("independent matrix/stock VS disagreement")
    # Use guest projection only after independent actual shader agreement.
    if mask(data,tri)!=counts:raise ValueError("guest/host pixel count mismatch")
    print("JET2_LIVE_VISUAL_ORACLE PASS: actual pixel mask and four stock weighted VS traces")
def selftest():
    tri=[(336.,386.),(304.,386.),(320.,360.)];data=bytearray(W*H*3)
    for y in range(H):
        for x in range(W):
            if all(edge(tri[i],tri[(i+1)%3],(x+.5,y+.5))>=0 for i in range(3)):data[3*(y*W+x):3*(y*W+x)+3]=b"\xff\x00\xff"
    counts=mask(HEADER+data,tri)
    for bad in (HEADER+bytes(W*H*3),HEADER+data[:-1],HEADER+b"\xff\x00\xff"+data[3:]):
        try:mask(bad,tri)
        except ValueError:continue
        raise AssertionError("incorrect pixel fixture accepted")
    lines=["JET2_TITLE_LIVE DRAW: camera viewport0 visible model=0, stock object delta=10 frame=2524 after=2525 serial=2525",
           "JET2_LIVE_VISUAL FIRST_FADE global=e5000000 over=0 camera=00000000 frame=2524",
           "JET2_LIVE_VISUAL TRACE_BEGIN: original camera RunFrame frame=2579",
           "JET2_LIVE_VISUAL TRACE_END: original camera RunFrame frame=2579 after=2580 serial=2580",
           "JET2_LIVE_VISUAL CLEAR_FADE global=00000000 over=1 camera=00000000 frame=2579 actor=56",
           "JET2_LIVE_VISUAL CAPTURE: actual original frame=2579 serial=2580",
           "JET2_LIVE_VISUAL DRAW: camera viewport0 visible model=0, stock object delta=10 frame=2579 after=2580 serial=2580",
           "JET2_LIVE_PLAYER_VISUAL projected=(336.000,386.000)(304.000,386.000)(320.000,360.000) interior=%d errors=%d mark=%d outside=%d"%counts]
    one=["JET2_TITLE_TRACE SHADERS frame=2579 attr=003f program=1 vs=8e83aa3e7e19bdbb ps=dddd88f1dee35387 ready=1/1 tex=1010 dims=2,0,2,0"]
    for i,(v,xy) in enumerate(zip(((-1.5,.2,0),(1.5,.2,0),(0,2.4,0)),tri)):
        one.append("JET2_TITLE_TRACE V%d xyz=%f,%f,%f cpu=%f,%f,0.9,30.0"%(i,*v,*xy))
    one.append("JET2_TITLE_TRACE GPU submit=1 target=640x480 tex0=1 init=1 tex0_format=133 tex0_extent=4x4 vbytes=3392 pbytes=528")
    earlier=["JET2_TITLE_LIVE TRACE_BEGIN: original camera RunFrame frame=2524"]+[one[0].replace("frame=2579","frame=2524"),one[-1]]+["JET2_TITLE_LIVE TRACE_END: original camera RunFrame frame=2524 after=2525 serial=2525"]
    native=earlier+lines[:3]+one*4+lines[3:]
    raw=[x if "GPU submit=" not in x else "JET2_TITLE_TRACE GPU submit=" for x in native]
    visual(raw,native,HEADER+data)
    initial,late=split_trace(native);raw_initial,raw_late=split_trace(raw)
    live.trace(raw_initial,initial);live.trace(raw_late,late)
    assert len([x for x in late if live.SHADERS.search(x)])==4 and len([x for x in initial if live.SHADERS.search(x)])==1
    for wrong in (native+[lines[2]],[x.replace("TRACE_END: original camera RunFrame frame=2579","TRACE_END: original camera RunFrame frame=2524") for x in native]):
        try:split_trace(wrong)
        except ValueError:continue
        raise AssertionError("incorrect independent fade trace accepted")
    for wrong in (earlier+lines[:3]+one*3+lines[3:],earlier+lines[:3]+[x.replace("cpu=336.000000","cpu=337.000000") for x in one*4]+lines[3:],
                  [x.replace("CLEAR_FADE global=00000000","CLEAR_FADE global=01000000") for x in native]):
        try:visual(raw,wrong,HEADER+data)
        except ValueError:continue
        raise AssertionError("incorrect stock vertex trace accepted")
    print("JET2_LIVE_VISUAL_SELFTEST PASS",counts)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path);p.add_argument("--fixture",type=Path);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not a.log or not a.dir or not a.fixture:p.error("log, dir, fixture required")
        lines=a.log.read_text(errors="replace").splitlines();rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir)
        native=(a.dir/"jet2_360_synthetic_title_live_visual.log").read_text(errors="replace").splitlines()
        live.sequence(lines);live.motion(lines);story.verify_marks(a.fixture)
        initial,late=split_trace(lines);native_initial,native_late=split_trace(native)
        live.trace(initial,native_initial);live.trace(late,native_late)
        visual(lines,native,(a.dir/"jet2_title_live_visual.ppm").read_bytes())
