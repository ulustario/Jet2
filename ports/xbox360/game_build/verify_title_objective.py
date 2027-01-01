#!/usr/bin/env python3
"""Oracolo indipendente del singolo obiettivo reale dopo moto B55."""
import argparse,re
from pathlib import Path
import verify_title_live_story as live
import verify_title_menu_input as menu
import verify_title_story as story
CROSS=re.compile(r"JET2_OBJECTIVE CROSS sample=(\d+) previousZ=(-?\d+) z=(-?\d+)")
HIT=re.compile(r"JET2_OBJECTIVE LISTENER: actual opcode1 controller0 hit sample=(\d+)")
MARKS=("JET2_OBJECTIVE CREATE:","JET2_OBJECTIVE CROSS","JET2_OBJECTIVE LISTENER:","JET2_OBJECTIVE FREE:")
def objective(lines,samples):
 order=[]
 for key in MARKS:
  where=[i for i,line in enumerate(lines) if key in line]
  if len(where)!=1:raise ValueError("missing or duplicate actual objective marker "+key)
  order.append(where[0])
 if sorted(set(order))!=order:raise ValueError("objective chronological order")
 cross,prev,z=story.unique_match(lines,CROSS);hit,=story.unique_match(lines,HIT)
 if (cross,hit)!=(11,13) or not (prev< -250000<=z):raise ValueError("actual crossing or two-tick listener delay")
 if samples[9][-2]!=prev or samples[10][-2]!=z:raise ValueError("objective crossing differs from actual movement samples")
 return cross,hit
def selftest():
 rows=[tuple([0]*12+[1]) for _ in range(28)]
 rows[9]=tuple([0]*11+[-272829,1]);rows[10]=tuple([0]*11+[-133038,1])
 l=["JET2_OBJECTIVE CREATE: original CMD92, single region normal -Z","JET2_OBJECTIVE CROSS sample=11 previousZ=-272829 z=-133038","JET2_OBJECTIVE LISTENER: actual opcode1 controller0 hit sample=13","JET2_OBJECTIVE FREE: original CMD93 region removed after listener"]
 assert objective(l,rows)==(11,13)
 for bad in (l[:-1],l+list(l),[x.replace("sample=13","sample=11") for x in l],[x.replace("z=-133038","z=-133039") for x in l]):
  try:objective(bad,rows)
  except ValueError:continue
  raise AssertionError("incorrect objective accepted")
 print("JET2_OBJECTIVE_ORACLE_SELFTEST PASS")
if __name__=="__main__":
 p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path);p.add_argument("--fixture",type=Path);a=p.parse_args()
 if a.selftest:selftest()
 else:
  lines=a.log.read_text(errors="replace").splitlines();rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir);live.sequence(lines);samples=live.motion(lines)
  native=(a.dir/"jet2_360_synthetic_title_objective.log").read_text(errors="replace").splitlines();live.trace(lines,native);story.verify_marks(a.fixture);objective(lines,samples)
  for marker in ("JET2_OBJECTIVE PASS:","JET2_OBJECTIVE SHUTDOWN:"):
   if sum(marker in line for line in lines)!=1:raise ValueError("missing "+marker)
  print("JET2_OBJECTIVE_ORACLE PASS: real single-region and listener, live movement/render/cleanup")
