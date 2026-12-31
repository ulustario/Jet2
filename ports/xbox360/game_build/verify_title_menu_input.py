#!/usr/bin/env python3
"""Confronta le transizioni reali del titolo e i fronti effettivi PadHost."""
import argparse
import math
import tempfile
import subprocess
import sys
import re
from pathlib import Path
ROW=re.compile(r"JET2_TITLE_MENU_INPUT STEP phase=(\d+) frame=(\d+) state=(\d+) cursor=(\d+) "
               r"press=(\d+) held=(\d+) release=(\d+) menu=(\d+) direction=(\d+) reads=(\d+)")
PRIME="JET2_TITLE_MENU_INPUT PRIME: frame61 physical Start queued, tracker one tick behind"
RAW=re.compile(r"JET2_TITLE_MENU_INPUT RAW phase=(\d+) frame=(\d+) packet=(\d+) boundary=(\d+) trackerStart=(\d+) trackerA=(\d+) hat=(-?\d+) down=(\d+) armed=(\d+)")
BOUNDARY=(16,0,16,0,2,0,1,0,0)
HATS=(-1,-1,-1,-1,-1,18000,-1,0,-1)
MATERIAL=re.compile(r"JET2_TITLE_MENU_INPUT MATERIAL phase=(\d+) cursor=(\d+) slots=(\d+),(\d+),(\d+) colors=([0-9a-f]{8}),([0-9a-f]{8}),([0-9a-f]{8})",re.I)
RELEASE="JET2_TITLE_MENU_INPUT RELEASE: all three original material ownership slots retired"
PIXELS=re.compile(r"JET2_TITLE_MENU_INPUT PIXELS phase=(\d+) cursor=(\d+) frame=(\d+) serial=(\d+) checked=(\d+) errors=(\d+)")
FILES=("jet2_title_menu_first.ppm","jet2_title_menu_down.ppm","jet2_title_menu_up.ppm")
HEADER=b"P6\n640 480\n255\n"
W,H=640,480
# Indipendente dal readback guest: ricava limiti dalla camera originale
# (FOV 0xB6 -> tan angolo80, 640x480, occhio32,-24,-3900).
# Non legge i limiti o colori dal log del guest.
def bounds():
    p=320/(3900*math.tan(80*2*math.pi/65536))
    x0=math.floor(320+p*(44-32))+6;x1=math.ceil(320+p*(54-32))-6
    return tuple((x0,math.floor(240-p*(-10-12*i+24))+6,
                  x1,math.ceil(240-p*(-14-12*i+24))-6) for i in range(3))
def pixel_check(ppm,cursor):
    if len(ppm)!=len(HEADER)+W*H*3 or not ppm.startswith(HEADER):raise ValueError("bad RGB P6 menu image")
    rgb=memoryview(ppm)[len(HEADER):]
    checked=errors=0
    for i,(x0,y0,x1,y1) in enumerate(bounds()):
        expected=(255,160,0) if i==cursor else (100,100,100)
        for y in range(y0,y1):
            for x in range(x0,x1):
                k=(y*W+x)*3;checked+=1
                errors+=any(abs(rgb[k+c]-expected[c])>8 for c in range(3))
    if checked!=9216 or errors:raise ValueError(f"menu palette pixels failed: cursor={cursor} errors={errors}/{checked}")
    return checked

def verify_pixels(lines,rows,directory):
    found=[tuple(map(int,m.groups())) for line in lines if (m:=PIXELS.search(line))]
    if len(found)!=3:raise ValueError("missing three actual menu image captures")
    old_serial=0
    for i,(phase,cursor,frame,serial,checked,errors) in enumerate(found):
        if phase!=i or cursor!=(2 if i==1 else 0) or frame!=rows[(4,6,8)[i]][1] or serial<=old_serial or errors:
            raise ValueError(f"menu image/frame/serial binding invalid: {found[i]}")
        if checked!=pixel_check((directory/FILES[i]).read_bytes(),cursor):raise ValueError("guest image count mismatch")
        old_serial=serial

# Non dipende dalla sequenza temporale del logger Xenia: usa i frame guest.
# Tabella scritta dal contratto WaitForPress/PulsePressStart/RunTitleMenu,
# con saveExists=false, non dalla fixture del controller.
EXPECT=(
    (2,0,0,0,0,0,0),
    (3,0,1,1,0,0,0),
    (3,0,0,0,1,0,0),
    (4,0,1,1,0,0,0),
    (4,0,0,0,1,1,0),
    (4,2,8192,8192,0,2,2),
    (4,2,0,0,8192,3,0),
    (4,0,4096,4096,0,4,1),
    (4,0,0,0,4096,5,0),
)
def verify(lines):
    rows=[tuple(map(int,m.groups())) for line in lines if (m:=ROW.search(line))]
    if len(rows)!=9:raise ValueError(f"expected exactly 9 samples, got {len(rows)}")
    prev_frame=rows[0][1]-1
    prev_reads=0
    if rows[0][1]!=62:raise ValueError("title did not naturally wait 61 ticks and animate to frame1")
    for step,((phase,frame,*data,reads),expected) in enumerate(zip(rows,EXPECT)):
        if phase!=step or frame!=prev_frame+1 or reads<=prev_reads or tuple(data)!=expected:
            raise ValueError(f"wrong original state/input/cursor at phase {step}: {rows[step]}")
        prev_frame,prev_reads=frame,reads
    if sum(PRIME in line for line in lines)!=1:raise ValueError("missing exact physical Start prime at frame61")
    raw=[tuple(map(int,m.groups())) for line in lines if (m:=RAW.search(line))]
    if len(raw)!=9:raise ValueError("missing actual XAM/raw tracker samples")
    for i,(phase,frame,packet,boundary,start,a,hat,down,armed) in enumerate(raw):
        held=EXPECT[i][3]
        if (phase,frame,packet,boundary,start,a,hat,down,armed)!=(i,rows[i][1],min(i+1,8),BOUNDARY[i],128 if held==1 else 0,0,HATS[i],held,0xFFFFFFFF):
            raise ValueError(f"physical packet/tracker latency mismatch at phase {i}: {raw[i]}")
    palette=[m.groups() for line in lines if (m:=MATERIAL.search(line))]
    if len(palette)!=6:raise ValueError("missing actual menu material samples")
    previous_slots=None
    for i,raw in enumerate(palette,3):
        phase,cursor,*slots=map(int,raw[:5]);colors=tuple(map(lambda s:int(s,16),raw[5:]))
        if phase!=i or cursor!=EXPECT[i][1] or len(set(slots))!=3 or max(slots)>=4096 or (previous_slots and previous_slots!=slots):
            raise ValueError(f"material ownership mismatch {raw}")
        expected_colors=tuple(0xFFFFA000 if j==cursor else 0xFF646464 for j in range(3))
        if colors!=expected_colors:raise ValueError(f"material color mismatch {raw}")
        previous_slots=slots
    if sum(RELEASE in line for line in lines)!=1:raise ValueError("missing original material release")
    return rows

def selftest():
    valid=[f"JET2_TITLE_MENU_INPUT STEP phase={i} frame={62+i} state={s} cursor={c} press={p} held={h} release={r} menu={m} direction={d} reads={100+i*3}"
           for i,(s,c,p,h,r,m,d) in enumerate(EXPECT)]
    valid.append(PRIME)
    for i,(_,_,_,held,*_) in enumerate(EXPECT):
        valid.append(f"JET2_TITLE_MENU_INPUT RAW phase={i} frame={62+i} packet={min(i+1,8)} boundary={BOUNDARY[i]} trackerStart={128 if held==1 else 0} trackerA=0 hat={HATS[i]} down={held} armed=4294967295")
    for i,(_,cursor,*_) in enumerate(EXPECT[3:],3):
        colors=",".join(f"{(0xFFFFA000 if j==cursor else 0xFF646464):08x}" for j in range(3))
        valid.append(f"JET2_TITLE_MENU_INPUT MATERIAL phase={i} cursor={cursor} slots=2,3,7 colors={colors}")
    valid.append(RELEASE)
    verify(valid)
    for invalid in (valid[:-1],valid[::-1],valid[:5]+[valid[5].replace("cursor=2","cursor=1")]+valid[6:],
                    valid[:1]+[valid[1].replace("press=1","press=0")]+valid[2:],
                    [re.sub(r"reads=\d+","reads=100",r) for r in valid],
                    [r.replace("slots=2,3,7","slots=2,2,7") for r in valid],
                    [r.replace("ffffa000","ffffffff") for r in valid],
                    [r for r in valid if r!=PRIME],
                    [r.replace("boundary=16","boundary=4096") for r in valid],
                    [r.replace("trackerStart=128","trackerStart=0") for r in valid],
                    [r.replace("armed=4294967295","armed=0") for r in valid]):
        try:verify(invalid)
        except ValueError:continue
        raise AssertionError("oracle accepted incorrect title input sequence")
    # Genera soltanto colori artificiali, prova sia tre interni corretti
    # sia immagine nera, palette errata e seriale duplicato.
    rows=verify(valid)
    with tempfile.TemporaryDirectory() as name:
        d=Path(name);pixel_lines=[]
        for i,cursor in enumerate((0,2,0)):
            img=bytearray(W*H*3)
            for j,(x0,y0,x1,y1) in enumerate(bounds()):
                px=bytes((255,160,0) if j==cursor else (100,100,100))
                for y in range(y0,y1):img[(y*W+x0)*3:(y*W+x1)*3]=px*(x1-x0)
            (d/FILES[i]).write_bytes(HEADER+img)
            pixel_lines.append(f"JET2_TITLE_MENU_INPUT PIXELS phase={i} cursor={cursor} frame={rows[(4,6,8)[i]][1]} serial={100+i} checked=9216 errors=0")
        verify_pixels(pixel_lines,rows,d)
        # Verifica anche il vero entry point usato da Actions, non soltanto
        # le funzioni chiamate direttamente dal selftest.
        log=d/"synthetic-selftest.log"
        log.write_text("\n".join(valid+pixel_lines)+"\n",encoding="utf-8")
        cli=[sys.executable,str(Path(__file__).resolve()),"--log",str(log),"--dir",str(d)]
        result=subprocess.run(cli,check=True,capture_output=True,text=True)
        if "JET2_TITLE_MENU_INPUT_ORACLE PASS" not in result.stdout:raise AssertionError("CLI did not verify fixtures")
        missing=subprocess.run(cli[:-2],capture_output=True,text=True)
        if missing.returncode!=2 or "--log and --dir required" not in missing.stderr:raise AssertionError("CLI accepted missing --dir")
        log.write_text("\n".join(valid[:-1]+pixel_lines)+"\n",encoding="utf-8")
        invalid=subprocess.run(cli,capture_output=True,text=True)
        if invalid.returncode==0 or "missing original material release" not in invalid.stderr:raise AssertionError("CLI accepted missing release")
        for bad in (pixel_lines[:-1], [pixel_lines[0],pixel_lines[1].replace("serial=101","serial=100"),pixel_lines[2]],
                    [pixel_lines[0],pixel_lines[1].replace("cursor=2","cursor=0"),pixel_lines[2]]):
            try:verify_pixels(bad,rows,d)
            except ValueError:continue
            raise AssertionError("oracle accepted invalid actual pixel binding")
        for bad in (HEADER+bytes(W*H*3),(d/FILES[0]).read_bytes(),b"P6\n1 1\n255\n\0\0\0"):
            try:pixel_check(bad,2)
            except ValueError:continue
            raise AssertionError("oracle accepted incorrect image")
    print("JET2_TITLE_MENU_INPUT_ORACLE_SELFTEST PASS")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--selftest",action="store_true")
    p.add_argument("--log",type=Path)
    p.add_argument("--dir",type=Path)
    args=p.parse_args()
    if args.selftest:selftest()
    else:
        if not args.log or not args.dir:p.error("--log and --dir required")
        lines=args.log.read_text(encoding="utf-8",errors="replace").splitlines()
        rows=verify(lines);verify_pixels(lines,rows,args.dir)
        print(f"JET2_TITLE_MENU_INPUT_ORACLE PASS original 2->3->4, cursor0->2->0, {len(rows)} steps, 3 actual PPM/27648 palette pixels")
