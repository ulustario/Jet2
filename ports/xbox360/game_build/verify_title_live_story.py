#!/usr/bin/env python3
"""Oracolo indipendente dei pacchetti XAM, moto e script stock della missione live."""
import argparse
import math
import re
from pathlib import Path
import verify_title_menu_input as menu
import verify_title_story as story
SAMPLE=re.compile(r"JET2_TITLE_LIVE SAMPLE tick=(\d+) frame=(\d+) packet=(\d+) boundary=(-?\d+) tracker=(-?\d+) magnitude=(\d+) quant=(\d+) cameraYaw=(\d+) inputYaw=(\d+) speed=(-?\d+) x=(-?\d+) y=(-?\d+) z=(-?\d+) ground=(\d+)")
BASE=re.compile(r"JET2_TITLE_LIVE BASE: frame=(\d+) speed=(-?\d+) x=(-?\d+) z=(-?\d+)")
# Remap esatto dal codice originale host/input e CGamepad, poi PadHost.
def expected_axis():
    dead=.20; length=24576/32767; to=.36+(length-dead)/(1-dead)*(.64)
    legacy=math.floor(to*32767+.5);tracker=int(-legacy*10000/32767)
    magnitude=(abs(tracker)*.0001/math.sqrt(2)-.25)*2.2222223
    return tracker,magnitude,int(magnitude*65535)
def motion(lines):
    frame,speed,x,z=story.unique_match(lines,BASE);speed/=1e6;x/=1e6;z/=1e6
    if abs(speed)>.001:raise ValueError("nonzero live baseline")
    rows=[tuple(map(int,m.groups())) for line in lines if (m:=SAMPLE.search(line))]
    if len(rows)!=28:raise ValueError("missing real 12+16 samples")
    tracker,magnitude,quant=expected_axis();press=None
    for i,(tick,nextframe,packet,boundary,raw,micro,q,camera_yaw,input_yaw,vel,px,py,pz,ground) in enumerate(rows):
        active=i<12
        if (tick,nextframe,packet,boundary,raw,ground)!=(i+1,frame+1,11 if i<11 else 12,24576 if i<11 else 0,tracker if active else 0,1):raise ValueError(f"incorrect physical/one-tick boundary {rows[i]}")
        if abs(micro-int(magnitude*1e6 if active else 0))>12 or abs(q-(quant if active else 0))>2 or (input_yaw!=(camera_yaw if active else 0)):
            raise ValueError(f"raw remap/quantization/camera yaw mismatch {rows[i]}")
        want=speed+(q/65535-speed)*.05/2.5
        if not active and abs(want)<.05:want=0
        vel/=1e6;px/=1e6;py/=1e6;pz/=1e6
        if abs(vel-want)>.003 or abs(px-x)>.02 or abs(py)>.02 or pz<z-.002 or pz>7.5:raise ValueError(f"stock speed/ground/position mismatch {rows[i]}")
        if active and not (vel>speed+.001 and pz>z+.001):raise ValueError("no active acceleration/displacement")
        if not active and vel>speed+.001:raise ValueError("no coast deceleration")
        if i==11:press=(vel,pz)
        frame,speed,x,z=nextframe,vel,px,pz
    if not press or press[0]<.1 or press[1]<-.5 or speed>=press[0]-.01 or z<=press[1]+.1:raise ValueError("actual motion round incomplete")
    return rows

BEGIN=re.compile(r"JET2_TITLE_LIVE TRACE_BEGIN: original camera RunFrame frame=(\d+)")
END=re.compile(r"JET2_TITLE_LIVE TRACE_END: original camera RunFrame frame=(\d+) after=(\d+) serial=(\d+)")
DRAW=re.compile(r"JET2_TITLE_LIVE DRAW: camera viewport0 visible model=0, stock object delta=(\d+) frame=(\d+) after=(\d+) serial=(\d+)")
SHADERS=re.compile(r"JET2_TITLE_TRACE SHADERS frame=(\d+) attr=([0-9a-f]{4}) program=(\d+) vs=([0-9a-f]{16}) ps=([0-9a-f]{16}) ready=(\d)/(\d) tex=(\d{4}) dims=([0-9,]+)",re.I)
GPU=re.compile(r"JET2_TITLE_TRACE GPU submit=([01]) target=(\d+)x(\d+) tex0=(\d+) init=(\d+) tex0_format=(\d+) tex0_extent=(\d+)x(\d+) vbytes=(\d+) pbytes=(\d+)")
def trace_events(lines,native):
    out=[]
    for line in lines:
        for name,pattern in (("begin",BEGIN),("end",END),("draw",DRAW),("shader",SHADERS)):
            if (m:=pattern.search(line)):
                out.append((name,m.groups()));break
        else:
            if "JET2_TITLE_TRACE GPU submit=" in line:
                if native:
                    m=GPU.search(line)
                    if not m:raise ValueError("missing complete native GPU submit")
                    out.append(("gpu",m.groups()))
                else:out.append(("gpu",())) # only prefix in fragmented Xenia DbgPrint
    return out

def trace(lines,native_lines):
    # Xenia DbgPrint splits fprintf arguments into individual records (verified
    # in B53 visual). All shader fields and chronological event prefixes are
    # cross-checked from the actual Xenia log; complete GPU fields come from
    # the exact native guest log archived next to the XEX. No fragment repair.
    raw=trace_events(lines,False);actual=trace_events(native_lines,True)
    if raw!=[(k,() if k=="gpu" else v) for k,v in actual]:raise ValueError("native/Xenia trace chronology mismatch")
    open_frame=None;completed={};body=False;await_submit=False;draw=None
    for kind,values in actual:
        if kind=="begin":
            frame,=map(int,values)
            if open_frame is not None or frame in completed or draw is not None:raise ValueError("duplicate or nonoriginal camera frame")
            open_frame=frame;body=False;await_submit=False
        elif kind=="end":
            frame,after,serial=map(int,values)
            if open_frame!=frame or after!=frame+1 or not serial or await_submit:raise ValueError("invalid camera frame end or missing body submit")
            completed[frame]=(after,serial,body);open_frame=None
        elif kind=="shader":
            frame,attr,program,vs,ps,v,p,tex,dims=values
            if open_frame!=int(frame) or await_submit:raise ValueError("shader outside original camera frame or no submit")
            await_submit=attr.lower()=="003f" and program=="1" and vs.lower()=="8e83aa3e7e19bdbb" and ps.lower()=="dddd88f1dee35387"
            if await_submit and (v,p)!=("1","1"):raise ValueError("actual weighted shader not ready")
        elif kind=="gpu":
            if open_frame is None:raise ValueError("GPU submit outside actual camera frame")
            if await_submit:
                ok,w,h,tex0,init,fmt,tw,th,vbytes,pbytes=map(int,values)
                if ok!=1 or (w,h)!=(640,480) or tex0!=1 or init!=1 or min(vbytes,pbytes)<=0:raise ValueError("actual body GPU submit failed or invalid resources")
                body=True;await_submit=False
        elif kind=="draw":
            objects,frame,after,serial=map(int,values)
            if draw is not None or open_frame is not None or not objects or completed.get(frame)!=(after,serial,True):raise ValueError("missing exact weighted GPU proof on original draw frame")
            draw=frame
    if open_frame is not None or draw is None or not 1<=len(completed)<=4:raise ValueError("no exact live weighted body shader/submit")

def sequence(lines):
    frame,timer=story.unique_match(lines,story.SELECT)
    if frame!=72 or timer<=60 or timer>180:raise ValueError("original title selection")
    for pat in (r"JET2_TITLE_STORY PRIME: frame=71 packet=9 boundary=16 trackerStart=0 armed=4294967295",
                r"JET2_TITLE_STORY SELECT_RAW: frame=72 packet=10 boundary=0 trackerStart=128 armed=4294967295",
                r"JET2_TITLE_STORY SELECT_RELEASE: frame=73 packet=10 boundary=0 trackerStart=0 release=1"):
        story.unique_match(lines,re.compile(pat))
    live,samples=story.unique_match(lines,re.compile(r"JET2_TITLE_STORY TITLE_AUDIO: continuous ticks=(\d+) rate=48000 samples=(\d+) before New Game"))
    cue,stat,previous=story.unique_match(lines,re.compile(r"JET2_TITLE_STORY ADX SAMPLE: request30 rate=48000 samples=(\d+) stat=(\d+) previous=(\d+)"))
    if live!=180-timer or samples<=0 or not (0<=previous<cue and 0<stat<5):raise ValueError("original cue progress")
    steps=[tuple(map(int,m.groups())) for line in lines if (m:=story.SEQUENCE.search(line))];ticks=dict(steps)
    if tuple(s for s,_ in steps)!=(13,14,17,18,19,28,29,30,31,0) or steps[0][1]!=1 or any(b[1]<=a[1] for a,b in zip(steps,steps[1:])):raise ValueError("original sequence")
    load,=story.unique_match(lines,re.compile(r"JET2_TITLE_LIVE LOAD: .* tick=(\d+)"));remove,=story.unique_match(lines,re.compile(r"JET2_TITLE_LIVE REMOVE: .* tick=(\d+)"));free,=story.unique_match(lines,re.compile(r"JET2_TITLE_LIVE FREE: .* tick=(\d+)"))
    exit100,=story.unique_match(lines,re.compile(r"JET2_TITLE_LIVE EXIT100: .* tick=(\d+)"));gone,=story.unique_match(lines,story.RETIRED);manager,=story.unique_match(lines,story.MANAGER)
    if not (ticks[30]<=load and load+60<=remove<free==load+120 and exit100==free+1 and gone==exit100+1 and manager==gone+1 and ticks[31]==manager+1 and ticks[0]==ticks[31]+1):raise ValueError("original live ownership/WAIT/exit exact ticks")
    blink,=story.unique_match(lines,re.compile(r"JET2_TITLE_LIVE BLINK: original part0 slot2 registered frame=(\d+)"))
    # Exec1Default increments frameCounter after UpdatePose/Blink; the
    # actual post-frame snapshot is one frame ahead of the blink input.
    if not (1<=blink<=60 and ((blink-1)%60<=5 or 21<=(blink-1)%60<=25)):
        raise ValueError("actual original Blink phase/slot2")
    for marker in ("JET2_TITLE_LIVE SELECT_PHYSICAL: port=2", "JET2_TITLE_LIVE ACTOR:", "JET2_TITLE_LIVE DRAW:","JET2_TITLE_LIVE MOVEMENT:","JET2_TITLE_LIVE PASS:","JET2_TITLE_LIVE SHUTDOWN:","JET2_TITLE_STORY DEMO_RETIRED:","JET2_TITLE_STORY TITLE_RETIRED:","JET2_TITLE_STORY PRESS:","JET2_TITLE_STORY SETUP2:","JET2_TITLE_STORY SETUP3:"):
        if sum(marker in line for line in lines)!=1:raise ValueError("missing or repeated "+marker)

def selftest():
    t,m,q=expected_axis();speed=0.;z=-1.;frame=5
    lines=[f"JET2_TITLE_LIVE BASE: frame={frame} speed=0 x=1000000 z=-1000000"]
    for i in range(28):
        active=i<12;quant=q if active else 0;speed+=(quant/65535-speed)*.02;z+=speed;frame+=1
        lines.append(f"JET2_TITLE_LIVE SAMPLE tick={i+1} frame={frame} packet={11 if i<11 else 12} boundary={24576 if i<11 else 0} tracker={t if active else 0} magnitude={int(m*1e6) if active else 0} quant={quant} cameraYaw=0 inputYaw=0 speed={int(speed*1e6)} x=1000000 y=0 z={int(z*1e6)} ground=1")
    motion(lines)
    shader=["JET2_TITLE_LIVE TRACE_BEGIN: original camera RunFrame frame=12",
        "JET2_TITLE_TRACE SHADERS frame=12 attr=003f program=1 vs=8e83aa3e7e19bdbb ps=dddd88f1dee35387 ready=1/1 tex=1010 dims=2,0,2,0",
        "JET2_TITLE_TRACE GPU submit=1 target=640x480 tex0=1 init=1 tex0_format=133 tex0_extent=4x4 vbytes=2096 pbytes=528",
        "JET2_TITLE_LIVE TRACE_END: original camera RunFrame frame=12 after=13 serial=13",
        "JET2_TITLE_LIVE DRAW: camera viewport0 visible model=0, stock object delta=3 frame=12 after=13 serial=13"]
    raw=[x if "GPU submit=" not in x else "JET2_TITLE_TRACE GPU submit=" for x in shader]
    trace(raw,shader)
    for invalid in (lines[:-1],[x.replace("packet=11","packet=9") for x in lines],[x.replace("tracker=-8000","tracker=-7500") for x in lines],[x.replace("ground=1","ground=0") for x in lines]):
        try:motion(invalid)
        except ValueError:continue
        raise AssertionError("accepted wrong synthetic oracle selftest")
    for invalid_raw,invalid_native in ((raw,shader[:-1]),(raw,[]),(raw,[x.replace("submit=1","submit=0") for x in shader]),
         (raw,[x.replace("ready=1/1","ready=0/1") for x in shader]),
         (raw,raw),(raw+[raw[-1]],shader+[shader[-1]]),
         (raw+raw,shader+shader),
         ([x.replace("SHADERS frame=12","SHADERS frame=99") for x in raw],[x.replace("SHADERS frame=12","SHADERS frame=99") for x in shader]),
         ([x.replace("after=13","after=14") for x in raw],[x.replace("after=13","after=14") for x in shader]),
         (raw[:-1],shader[:-1])):
        try:trace(invalid_raw,invalid_native)
        except ValueError:continue
        raise AssertionError("accepted incorrect shader/submit or trace frame")
    seq=["JET2_TITLE_STORY SELECT: native Start, state7 chosen=1, global New Game, silent ADX request30 frame=72 timer=109",
         "JET2_TITLE_STORY PRIME: frame=71 packet=9 boundary=16 trackerStart=0 armed=4294967295",
         "JET2_TITLE_STORY SELECT_RAW: frame=72 packet=10 boundary=0 trackerStart=128 armed=4294967295",
         "JET2_TITLE_STORY SELECT_RELEASE: frame=73 packet=10 boundary=0 trackerStart=0 release=1",
         "JET2_TITLE_STORY TITLE_AUDIO: continuous ticks=71 rate=48000 samples=1000 before New Game",
         "JET2_TITLE_STORY ADX SAMPLE: request30 rate=48000 samples=100 stat=3 previous=50",
         "JET2_TITLE_LIVE LOAD: test tick=25","JET2_TITLE_LIVE REMOVE: test tick=85","JET2_TITLE_LIVE FREE: test tick=145","JET2_TITLE_LIVE EXIT100: test tick=146",
         "JET2_TITLE_STORY MISSION_RETIRED: original EndQuitExit and resource release tick=147",
         "JET2_TITLE_STORY MANAGER_RETIRED: next original tick=148"]
    seq += [f"JET2_TITLE_STORY SEQUENCE state={s} tick={t}" for s,t in zip((13,14,17,18,19,28,29,30,31,0),(1,2,3,4,7,8,9,10,149,150))]
    seq += ["JET2_TITLE_LIVE BLINK: original part0 slot2 registered frame=1","JET2_TITLE_LIVE SELECT_PHYSICAL: port=2","JET2_TITLE_LIVE ACTOR:", "JET2_TITLE_LIVE DRAW:","JET2_TITLE_LIVE MOVEMENT:","JET2_TITLE_LIVE PASS:","JET2_TITLE_LIVE SHUTDOWN:","JET2_TITLE_STORY DEMO_RETIRED:","JET2_TITLE_STORY TITLE_RETIRED:","JET2_TITLE_STORY PRESS:","JET2_TITLE_STORY SETUP2:","JET2_TITLE_STORY SETUP3:"]
    sequence(seq)
    for invalid in ([x for x in seq if "BLINK:" not in x],[x.replace("registered frame=1","registered frame=8") if "BLINK:" in x else x for x in seq]):
        try:sequence(invalid)
        except ValueError:continue
        raise AssertionError("accepted absent or wrong actual Blink phase")
    for invalid in ([x.replace("port=2","port=0") for x in seq],[x.replace("test tick=145","test tick=144") for x in seq],[x.replace("trackerStart=128","trackerStart=0") for x in seq],seq[:-1]):
        try:sequence(invalid)
        except ValueError:continue
        raise AssertionError("accepted wrong active story sequence")
    print("JET2_TITLE_LIVE_ORACLE_SELFTEST PASS")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path);p.add_argument("--fixture",type=Path);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not a.log or not a.dir or not a.fixture:p.error("--log, --dir and --fixture required")
        lines=a.log.read_text(encoding="utf-8",errors="replace").splitlines();rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir)
        sequence(lines);motion(lines);native=(a.dir/"jet2_360_synthetic_title_live_story.log").read_text(encoding="utf-8",errors="replace").splitlines();trace(lines,native);story.verify_marks(a.fixture)
        print("JET2_TITLE_LIVE_ORACLE PASS: real menu PPM, port2/logical4, 12+16 motion samples, exact weighted body GPU submit, story cleanup")
