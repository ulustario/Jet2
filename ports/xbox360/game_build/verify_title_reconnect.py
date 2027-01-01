#!/usr/bin/env python3
"""Oracolo indipendente del percorso reale di riconnessione, senza stati forzati."""
import argparse,re
from pathlib import Path
import verify_title_story as story
import verify_title_menu_input as menu
PAT=re.compile(r"JET2_RECONNECT (\w+) tick=(\d+) packet=(\d+) boundary=(\d+) tracker=(\d+)")
def verify(lines):
 rows=[(m[1],*map(int,m.groups()[1:])) for line in lines if (m:=PAT.search(line))]
 expected=("OPEN","QUEUE_OFF","OFF_MESSAGE","QUEUE_ON","RESTORED","QUEUE_START","CLOSE_EDGE","RESUMED")
 if tuple(r[0] for r in rows)!=expected:raise ValueError("actual reconnect stages")
 t=[r[1] for r in rows];p=[r[2] for r in rows]
 if not (t[1]==t[0]+3 and t[1]<t[2]<=t[1]+3 and t[3]==t[2]+5 and t[3]<t[4]<=t[3]+5 and t[5]==t[4]+3 and t[5]<t[6]<=t[5]+3 and t[6]<t[7]<=t[6]+5):raise ValueError("reconnect chronology")
 if p!=[10,11,11,12,12,13,14,14]:raise ValueError("actual XAM packet chronology")
 if [r[3:] for r in rows]!=[(1,1),(0,1),(0,0),(1,0),(1,1),(1,1),(1,1),(1,1)]:raise ValueError("boundary versus tracker")
 return t[-1]
def selftest():
 rows=[f"JET2_RECONNECT {n} tick={t} packet={p} boundary={b} tracker={c}" for n,t,p,b,c in zip(("OPEN","QUEUE_OFF","OFF_MESSAGE","QUEUE_ON","RESTORED","QUEUE_START","CLOSE_EDGE","RESUMED"),(20,23,25,30,33,36,38,40),(10,11,11,12,12,13,14,14),(1,0,0,1,1,1,1,1),(1,1,0,0,1,1,1,1))]
 assert verify(rows)==40
 for bad in (rows[:-1],rows+rows,[x.replace("packet=13","packet=10") for x in rows]):
  try:verify(bad)
  except ValueError:continue
  raise AssertionError("invalid accepted")
 print("JET2_RECONNECT_ORACLE_SELFTEST PASS")
if __name__=="__main__":
 p=argparse.ArgumentParser(description=__doc__);p.add_argument("--selftest",action="store_true");p.add_argument("--log",type=Path);p.add_argument("--dir",type=Path);p.add_argument("--fixture",type=Path);a=p.parse_args()
 if a.selftest:selftest()
 else:
  lines=a.log.read_text(errors="replace").splitlines();rows=menu.verify(lines);menu.verify_pixels(lines,rows,a.dir);story.verify_sequence(lines,rows[-1][1]);story.verify_marks(a.fixture);done=verify(lines)
  wait,=story.unique_match(lines,story.WAIT)
  if wait<done:raise ValueError("WAIT before reconnect resume")
  for m in ("JET2_RECONNECT SELECT_PHYSICAL: port=2","JET2_RECONNECT PASS:","JET2_RECONNECT SHUTDOWN:"):
   if sum(m in x for x in lines)!=1:raise ValueError("missing "+m)
  print("JET2_RECONNECT_ORACLE PASS: actual port2 window/message/restore, original story WAIT and cleanup")
