#!/usr/bin/env python3
"""Oracolo indipendente dei due veri sort draw, profondità e blend BC2."""
import argparse,math,re,struct
from pathlib import Path
import verify_title_live_story as live
import verify_title_live_visual as visual
import verify_title_live_floor as floor
import verify_title_story as story
import verify_title_menu_input as menu
import verify_live_sorted as sortedscene

NUM=r"(-?\d+(?:\.\d+)?)"
ORDER=re.compile(r"JET2_LIVE_SORTED ORDER: frame=(\d+) serial=(\d+) first=3 depth="+NUM+r" key=([0-9a-f]{8}) offset="+NUM+r" slot=(\d+) second=2 depth="+NUM+r" key=([0-9a-f]{8}) offset="+NUM+r" slot=(\d+)")
PIX=re.compile(r"JET2_LIVE_SORTED PIXELS: near=(\d+) far=(\d+) overlap=(\d+) errors=(\d+) outside=(\d+) minDepthGap="+NUM)
PASS="JET2_LIVE_SORTED PASS: original StageBin far before near, actual BC2 blending and geometry"

def sorted_trace(native,frame):
    # The full actual native/Xenia chronology is cross-checked first by B57.
    # From the late presented frame validate exactly two extra BC2 fixed draws.
    # Return a view excluding ONLY these already-validated blocks for B58's
    # floor-specific two-BC1 draw checker. Do not repair or modify raw logs.
    b=[i for i,x in enumerate(native) if visual.VISUAL_BEGIN.search(x)]
    e=[i for i,x in enumerate(native) if visual.VISUAL_END.search(x)]
    if len(b)!=1 or len(e)!=1 or b[0]>=e[0]:raise ValueError("invalid actual sorted trace window")
    starts=[i for i in range(b[0]+1,e[0]) if live.SHADERS.search(native[i])]
    removed=set();hashes=[];body=0
    for start,end in zip(starts,starts[1:]+[e[0]]):
        fr,attr,program,vs,ps,v,p,tex,dims=live.SHADERS.search(native[start]).groups()
        if int(fr)!=frame:raise ValueError("wrong actual sorted frame")
        if vs.lower()=="8e83aa3e7e19bdbb" and ps.lower()=="dddd88f1dee35387":body+=1
        submits=[(i,tuple(map(int,m.groups()))) for i in range(start+1,end) if (m:=live.GPU.search(native[i]))]
        bc2=[(i,g) for i,g in submits if g[5]==135]
        if not bc2:continue
        if len(submits)!=1 or len(bc2)!=1:raise ValueError("ambiguous actual stage BC2 submit")
        gi,g=bc2[0]
        if body!=4 or program!="0" or attr.lower()!="0205" or (v,p)!=("1","1") or tex!="1000" or dims!="2,0,0,0" or g[:8]!=(1,640,480,1,1,135,4,4) or min(g[8:])<=0:
            raise ValueError("wrong actual sorted BC2 pipeline/submit after body")
        draws=[(i,tuple(map(int,m.groups()))) for i in range(start+1,gi) if (m:=floor.DRAW.search(native[i]))]
        if len(draws)!=1:raise ValueError("missing actual sorted surface draw")
        d=draws[0][1]
        # Stock sorted pass inherits depth-write/stencil according to normal
        # draw list; require depth test + positive facing + exact blend funcs.
        if d[0]!=frame or d[1] not in (4,6) or d[2:6]!=(6,48,2,1) or d[7]!=6 or d[9:12]!=(1,4,5) or d[12:]!=(15,0,0,640,480):
            raise ValueError("wrong actual sorted cull/depth/blend")
        hashes.append((vs,ps));removed.update(range(start,gi+1))
    if len(hashes)!=2 or hashes[0]!=hashes[1]:raise ValueError("missing two actual sorted BC2 submits")
    return [x for i,x in enumerate(native) if i not in removed]

def extra(lines,native,data):
    cam=floor.unique(lines,native,floor.CAM)
    frame,serial=map(int,cam[:2]);eye=tuple(map(float,cam[2:5]));target=tuple(map(float,cam[5:8]));tangent,aspect=map(float,cam[9:])
    if cam[8]!="0":raise ValueError("unexpected roll")
    order=floor.unique(lines,native,ORDER)
    first,second=float(order[2]),float(order[6]);keys=(int(order[3],16),int(order[7],16))
    fs,ns=int(order[5]),int(order[9]);floor_slots=set(map(int,floor.unique(lines,native,floor.OWN)))
    if tuple(map(int,order[:2]))!=(frame,serial) or not first>second>0 or keys[0]<=keys[1] or fs==ns or fs in floor_slots or ns in floor_slots or float(order[4])!=.375 or float(order[8])!=.125:
        raise ValueError("wrong actual read-only sorted stage list")
    # Stock key uses binary32 of camera-space depth+radius, positive branch.
    if keys!=tuple(struct.unpack("<I",struct.pack("<f",d+4))[0]|0x80000000 for d in (first,second)):raise ValueError("wrong original radix key")
    basis,_,_=sortedscene.project(eye,target,tangent,aspect)
    depth=[sortedscene.dot(sortedscene.sub(v,eye),basis[2]) for v in sortedscene.TRANSLATIONS]
    if abs(first-depth[1])>.02 or abs(second-depth[0])>.02:raise ValueError("actual sorted centre disagrees with camera")
    filtered=sorted_trace(native,frame)
    # B58 still must pass from actual same PPM and prevalidated floor-only view.
    floor.extra(lines,filtered,data)
    result=sortedscene.verify(data,eye,target,tangent,aspect)
    px=floor.unique(lines,native,PIX)
    if tuple(map(int,px[:5]))!=(*result[:3],0,0) or abs(float(px[5])-result[3])>.005:raise ValueError("sorted host/guest pixel/depth disagreement")
    if any(sum(PASS in x for x in log)!=1 for log in (lines,native)):raise ValueError("missing actual sorted PASS")
    print("JET2_LIVE_SORTED_ORACLE PASS",result)

def selftest():
    b="JET2_LIVE_VISUAL TRACE_BEGIN: original camera RunFrame frame=100"
    e="JET2_LIVE_VISUAL TRACE_END: original camera RunFrame frame=100 after=101 serial=101"
    body="JET2_TITLE_TRACE SHADERS frame=100 attr=003f program=1 vs=8e83aa3e7e19bdbb ps=dddd88f1dee35387 ready=1/1 tex=1010 dims=2,0,2,0"
    s="JET2_TITLE_TRACE SHADERS frame=100 attr=0205 program=0 vs=1111222233334444 ps=aaaabbbbccccdddd ready=1/1 tex=1000 dims=2,0,0,0"
    d="JET2_TITLE_TRACE DRAW frame=100 vertices=4 indices=6 stride=48 cull=2 depth=1/1/6 stencil=1 blend=1/4/5 mask=15 scissor=0,0,640,480"
    g="JET2_TITLE_TRACE GPU submit=1 target=640x480 tex0=1 init=1 tex0_format=135 tex0_extent=4x4 vbytes=832 pbytes=528"
    bc1=[s,d.replace("blend=1","blend=0"),g.replace("format=135","format=133")]
    bc2=[s,d,g];rows=[b]+bc1*2+[body]*4+bc2*2+[e]
    assert sorted_trace(rows,100)==[b]+bc1*2+[body]*4+[e]
    for wrong in ([b]+bc2*2+[body]*4+[e],[b]+[body]*4+bc2+[e],[b]+[body]*4+bc2+[s,d.replace("blend=1","blend=0"),g]+[e],
                  [b]+[body]*4+bc2+[s,d,g.replace("submit=1","submit=0")]+[e]):
        try:sorted_trace(wrong,100)
        except ValueError:continue
        raise AssertionError("incorrect sorted BC2 trace accepted")
    print("JET2_LIVE_SORTED_TRACE_SELFTEST PASS")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path);p.add_argument("--fixture",type=Path);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not (a.log and a.dir and a.fixture):p.error("actual logs, PPM and fixture required")
        lines=a.log.read_text(errors="replace").splitlines();native=(a.dir/"jet2_360_synthetic_title_live_sorted.log").read_text(errors="replace").splitlines()
        data=(a.dir/"jet2_title_live_visual.ppm").read_bytes()
        rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir);live.sequence(lines);live.motion(lines);story.verify_marks(a.fixture)
        initial,late=visual.split_trace(lines);ni,nl=visual.split_trace(native)
        live.trace(initial,ni);live.trace(late,nl);visual.visual(lines,native,data)
        extra(lines,native,data)
