#!/usr/bin/env python3
"""Prova indipendente del frame reale live floor e del percorso B57 completo."""
import argparse,math,re
from pathlib import Path
import verify_title_live_story as live
import verify_title_live_visual as visual
import verify_title_story as story
import verify_title_menu_input as menu
import verify_live_floor as floor

NUM=r"(-?\d+(?:\.\d+)?)"
TRIPLE=r"\("+NUM+","+NUM+","+NUM+r"\)"
OWN=re.compile(r"JET2_LIVE_FLOOR LOADED: actual stage two distinct keys d2000001/d2000002 slots=(\d+),(\d+), two triangles each")
CAM=re.compile(r"JET2_LIVE_FLOOR CAMERA: frame=(\d+) serial=(\d+) eye="+TRIPLE+r" target="+TRIPLE+r" roll=(\d+) tangent="+NUM+r" aspect="+NUM)
BODY=re.compile(r"JET2_LIVE_FLOOR BODY: "+TRIPLE*3)
PIX=re.compile(r"JET2_LIVE_FLOOR PIXELS: floor=(\d+),(\d+) body=(\d+) covered=(\d+) errors=(\d+) outside=(\d+) minDepthGap="+NUM)
DRAW=re.compile(r"JET2_TITLE_TRACE DRAW frame=(\d+) vertices=(\d+) indices=(\d+) stride=(\d+) cull=(\d+) depth=(\d)/(\d)/(\d+) stencil=(\d) blend=(\d)/(\d+)/(\d+) mask=(\d+) scissor=(\d+),(\d+),(\d+),(\d+)")
PASS="JET2_LIVE_FLOOR PASS: actual original scene, two textures and foreground actor depth"

def unique(raw,native,pat):
    a=[m.groups() for x in raw if (m:=pat.search(x))];b=[m.groups() for x in native if (m:=pat.search(x))]
    if len(a)!=1 or a!=b:raise ValueError("missing/inconsistent floor guest marker")
    return a[0]

def floor_trace(late,frame):
    # Two real fixed-model textured, depth-writing triangle draws BEFORE actor.
    # No hard-coded new shader hash: both actual hashes must agree; native input
    # shape, opaque BC1 bind, successful GPU submit and exact pixels are mandatory.
    open_draw=None;floor_draws=[];body_seen=False
    for line in late:
        if (m:=live.SHADERS.search(line)):
            if open_draw is not None:raise ValueError("unclosed actual stage draw")
            fr,attr,program,vs,ps,v,p,tex,dims=m.groups()
            if int(fr)!=frame:raise ValueError("stage trace wrong frame")
            if vs.lower()=="8e83aa3e7e19bdbb" and ps.lower()=="dddd88f1dee35387":body_seen=True
            if program=="0" and attr.lower()=="0205" and tex=="1000" and dims=="2,0,0,0":
                if body_seen or (v,p)!=("1","1"):raise ValueError("late/invalid stage shader")
                open_draw=[vs,ps,None]
        elif open_draw is not None and (m:=DRAW.search(line)):
            values=tuple(map(int,m.groups()))
            if open_draw[2] is not None or values[0]!=frame or values[1] not in (4,6) or values[2:10]!=(6,48,2,1,1,6,0,0) or values[12:]!=(15,0,0,640,480):raise ValueError("actual stage shape/cull/depth/blend differs")
            open_draw[2]=values
        elif open_draw is not None and "JET2_TITLE_TRACE GPU submit=" in line:
            m=live.GPU.search(line)
            if not m or open_draw[2] is None:raise ValueError("missing actual floor submit")
            g=tuple(map(int,m.groups()))
            if g[:8]!=(1,640,480,1,1,133,4,4) or min(g[8:])<=0:raise ValueError("actual floor GPU or BC1 binding differs")
            floor_draws.append(tuple(open_draw[:2]));open_draw=None
    if open_draw is not None or not body_seen or len(floor_draws)!=2 or floor_draws[0]!=floor_draws[1]:raise ValueError("missing two stock stage draw submissions")

def extra(lines,native,data):
    a,b=unique(lines,native,OWN)
    if a==b:raise ValueError("aliased stage texture slots")
    cam=unique(lines,native,CAM);frame,serial=map(int,cam[:2]);eye=tuple(map(float,cam[2:5]));target=tuple(map(float,cam[5:8]))
    if cam[8]!="0":raise ValueError("unexpected stock camera roll")
    tangent,aspect=map(float,cam[9:]);actors=tuple(map(float,unique(lines,native,BODY)))
    actor=tuple(actors[i:i+3] for i in range(0,9,3))
    if [(int(x),int(y)) for line in lines if (m:=visual.CAP.search(line)) for x,y in [m.groups()]]!=[(frame,serial)]:raise ValueError("floor PPM not same original presented frame")
    floor_trace(visual.split_trace(native)[1],frame)
    # First actual body draw trace (the other three are checked by B57 verifier).
    actual=[]
    active=False
    for line in native:
        if (m:=live.SHADERS.search(line)):
            active=int(m[1])==frame and m[4].lower()=="8e83aa3e7e19bdbb" and m[5].lower()=="dddd88f1dee35387"
            if active and actual:break
        elif active and (m:=visual.VERT.search(line)):
            v=tuple(map(float,m.groups()[1:]));actual.append((v[3],v[4],v[6]/tangent))
    if len(actual)!=3 or any(math.dist(a[:2],b[:2])>.15 or abs(a[2]-b[2])>.01 for a,b in zip(actor,actual)):raise ValueError("depth oracle not actual stock body vertices")
    f,body,covered,gap=floor.verify(data,eye,target,tangent,aspect,actor)
    p=unique(lines,native,PIX);guest=tuple(map(int,p[:6]))
    if guest!=(*f,body,covered,0,0) or abs(float(p[6])-gap)>.005:raise ValueError("floor host/guest depth or counts differ")
    if any(sum(PASS in x for x in log)!=1 for log in (lines,native)):raise ValueError("no actual floor PASS")
    print("JET2_LIVE_FLOOR_ORACLE PASS",f,body,covered,gap)

def selftest():
    s="JET2_TITLE_TRACE SHADERS frame=100 attr=0205 program=0 vs=1111222233334444 ps=aaaabbbbccccdddd ready=1/1 tex=1000 dims=2,0,0,0"
    d="JET2_TITLE_TRACE DRAW frame=100 vertices=4 indices=6 stride=48 cull=2 depth=1/1/6 stencil=0 blend=0/4/5 mask=15 scissor=0,0,640,480"
    g="JET2_TITLE_TRACE GPU submit=1 target=640x480 tex0=1 init=1 tex0_format=133 tex0_extent=4x4 vbytes=832 pbytes=528"
    b="JET2_TITLE_TRACE SHADERS frame=100 attr=003f program=1 vs=8e83aa3e7e19bdbb ps=dddd88f1dee35387 ready=1/1 tex=1010 dims=2,0,2,0"
    one=[s,d,g];rows=one*2+[b];floor_trace(rows,100)
    for wrong in (one+[b],one*3+[b],one+[s,d.replace("depth=1/1/6","depth=1/0/6"),g,b],one+[s,d,g.replace("submit=1","submit=0"),b],[b]+one*2):
        try:floor_trace(wrong,100)
        except ValueError:continue
        raise AssertionError("incorrect stock floor trace accepted")
    print("JET2_LIVE_FLOOR_TRACE_SELFTEST PASS")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path);p.add_argument("--fixture",type=Path);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not (a.log and a.dir and a.fixture):p.error("actual logs, PPM and fixture required")
        lines=a.log.read_text(errors="replace").splitlines();native=(a.dir/"jet2_360_synthetic_title_live_floor.log").read_text(errors="replace").splitlines()
        data=(a.dir/"jet2_title_live_visual.ppm").read_bytes()
        rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir);live.sequence(lines);live.motion(lines);story.verify_marks(a.fixture)
        initial,late=visual.split_trace(lines);ni,nl=visual.split_trace(native)
        live.trace(initial,ni);live.trace(late,nl);visual.visual(lines,native,data)
        extra(lines,native,data)
