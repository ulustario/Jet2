#!/usr/bin/env python3
"""Oracolo indipendente: input fisico, rail originale, stato e teardown."""
import argparse
from pathlib import Path
import re
import verify_title_live_story as live
import verify_title_menu_input as menu
import verify_title_story as story

PAT=re.compile(r'JET2_GRIND SAMPLE tick=(\d+) frame=(\d+) packet=(\d+) boundary=(-?\d+) tracker=(-?\d+) quant=(\d+) state=(\d+) cam=(\d+) speed=(-?\d+) x=(-?\d+) y=(-?\d+) z=(-?\d+) segment=(\d+) t=(\d+) run=(\d+) longest=(\d+) score=(\d+) anim=(\d+) step=(-?\d+) look=(-?\d+)')
BASE=re.compile(r'JET2_TITLE_LIVE BASE: frame=(\d+) speed=(-?\d+) x=(-?\d+) z=(-?\d+)')
ENTER='JET2_GRIND ENTER: original StartGrind state3 camera5 own StageBin rail and score10'
PASS='JET2_GRIND PASS: actual input, owned rail traversal, original CMD77 and resource retirement'
SHUT='JET2_GRIND SHUTDOWN: original rail registration retired and native lifecycle clean'
MOVEMENT='JET2_TITLE_LIVE MOVEMENT: approach and sustained original stage grind across two segments'

def unique(lines,text):
    found=[i for i,line in enumerate(lines) if text in line]
    if len(found)!=1:raise ValueError('missing or duplicate '+text)
    return found[0]

def motion(lines):
    frame,speed,x,z=story.unique_match(lines,BASE);speed/=1e6;x/=1e6;z/=1e6
    if abs(speed)>.001 or abs(x-1)>.02 or abs(z+1)>.02:raise ValueError('neutral start')
    track,_,wantq=live.expected_axis()
    rows=[(idx,tuple(map(int,m.groups()))) for idx,line in enumerate(lines) if (m:=PAT.search(line))]
    if not 40<=len(rows)<=60:raise ValueError('sample count')
    entry=None;last_run=0;last_seg=0;saw_step=False;seg2=False;lastidx=-1
    for i,(idx,row) in enumerate(rows,1):
        tick,nf,packet,boundary,tracker,q,state,cam,vel,px,py,pz,seg,t,run,longest,score,anim,step,look=row
        active=i<=12
        if tick!=i or nf!=frame+1 or packet!=(11 if i<=11 else 12) or boundary!=(24576 if i<=11 else 0) or tracker!=(track if active else 0) or abs(q-(wantq if active else 0))>2:raise ValueError('raw input or sample chronology')
        vel,px,py,pz,t=[v/1e6 for v in (vel,px,py,pz,t)]
        if abs(px-1)>.02:raise ValueError('rail X')
        if entry is None and state!=3:
            expected=speed+(q/65535-speed)*.02
            if not active and abs(expected)<.05:expected=0
            if i>25 or abs(vel-expected)>.003 or abs(py)>.02 or pz<z-.002 or pz>.6 or seg or t or score or run or longest:raise ValueError('ground approach')
            if active and (vel<=speed+.001 or pz<=z+.001):raise ValueError('ground positive movement')
        else:
            if state!=3 or cam!=5 or seg not in (1,2) or not 0<=t<=1 or score!=10 or abs(py-.5)>.002:raise ValueError('rail state/score')
            start,end=(.5,24.) if seg==1 else (24.,55.)
            if abs(pz-(start+(end-start)*t))>.004:raise ValueError('rail segment interpolation')
            if entry is None:
                if not 12<i<=25 or seg!=1 or run or longest or not .5<=pz<=.7 or abs(vel-.9259259)>.003:raise ValueError('entry')
                entry=(i,idx)
            elif run!=last_run+1 or longest!=run or not last_seg<=seg<=last_seg+1 or abs(pz-z-speed)>.004 or abs(vel-(speed-.00046296295))>.003:raise ValueError('stock advance/brake/counter')
            saw_step|=anim==0x4c and abs(step-500000)<1000 and abs(look-750000)<1000
            seg2|=seg==2;last_run=run;last_seg=seg
        frame,speed,z=nf,vel,pz;lastidx=idx
    if not entry or last_run<28 or not saw_step or not seg2:raise ValueError('incomplete original traversal')
    e=unique(lines,ENTER);m=unique(lines,MOVEMENT);p=unique(lines,PASS);s=unique(lines,SHUT)
    if not rows[entry[0]-2][0]<e<entry[1] or not e<m<p<s or not lastidx<p:raise ValueError('rail marker chronology')
    return entry[0],last_run,z

def selftest():
    track,_,q=live.expected_axis();v=0.;z=-1.;entry=16;lines=['JET2_TITLE_LIVE BASE: frame=4 speed=0 x=1000000 z=-1000000']
    for i in range(1,51):
        active=i<=12;quant=q if active else 0
        if i<entry:
            v+=(quant/65535-v)*.02;z+=v;state=0;cam=0;y=0;seg=0;t=0;run=0;score=0;anim=0;step=2;look=4
        else:
            if i==entry:lines.append(ENTER);v=.9259259;z=.5
            else:z+=v;v-=.00046296295
            state=3;cam=5;y=.5;seg=1 if z<24 else 2;t=(z-.5)/23.5 if seg==1 else (z-24)/31;run=i-entry;score=10;anim=0x4c;step=.5;look=.75
        lines.append('JET2_GRIND SAMPLE tick=%d frame=%d packet=%d boundary=%d tracker=%d quant=%d state=%d cam=%d speed=%d x=1000000 y=%d z=%d segment=%d t=%d run=%d longest=%d score=%d anim=%d step=%d look=%d'%(i,i+4,11 if i<=11 else 12,24576 if i<=11 else 0,track if active else 0,quant,state,cam,int(v*1e6),int(y*1e6),int(z*1e6),seg,int(t*1e6),run,run,score,anim,int(step*1e6),int(look*1e6)))
        if i==45:lines.append(MOVEMENT)
    lines.extend((PASS,SHUT));assert motion(lines)[0]==entry
    for invalid in (lines[:-1],[x for x in lines if x!=ENTER],[x.replace('score=10','score=0') for x in lines],[x.replace('segment=2','segment=1') for x in lines],[x.replace('tracker=-8000','tracker=-7999') for x in lines],lines[:23]+lines[24:],lines+[PASS]):
        try:motion(invalid)
        except ValueError:continue
        raise AssertionError('accepted incorrect grind evidence')
    print('JET2_GRIND_ORACLE_SELFTEST PASS')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--selftest',action='store_true');p.add_argument('--log',type=Path);p.add_argument('--dir',type=Path);p.add_argument('--fixture',type=Path);a=p.parse_args()
    if a.selftest:selftest()
    else:
        if not a.log or not a.dir or not a.fixture:p.error('--log, --dir and --fixture required')
        raw=a.log.read_text(encoding='utf-8',errors='replace').splitlines();native=(a.dir/'jet2_360_synthetic_title_grind.log').read_text(encoding='utf-8',errors='replace').splitlines()
        rows=menu.verify(raw);menu.verify_pixels(raw,rows,a.dir);live.sequence(raw);live.trace(raw,native);story.verify_marks(a.fixture)
        a_result=motion(raw);b_result=motion(native)
        if a_result!=b_result or [PAT.search(x).groups() for x in raw if PAT.search(x)]!=[PAT.search(x).groups() for x in native if PAT.search(x)]:raise ValueError('raw/native grind sample mismatch')
        print('JET2_GRIND_ORACLE PASS',a_result)
