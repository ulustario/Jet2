#!/usr/bin/env python3
"""Regressione del distruttore originale, simbolicato nei tre crash run27."""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile
from native32_core import apply_core_fixups

p=argparse.ArgumentParser()
p.add_argument("decomp_src",type=Path)
args=p.parse_args()
rel="JSRF/Player/CCarriedBall.cpp"
raw=(args.decomp_src/rel).read_bytes()
staged=apply_core_fixups(rel,raw).decode("latin1")
match=re.search(r"inline CCarriedBall::~CCarriedBall\(\) \{.*?^\}",staged,re.S|re.M)
assert match and "if (g_lpActMan == NULL) return;" in match.group()
# Il corpo esatto del distruttore usa soltanto questi due confini.
# La fixture registra le chiamate quando il manager è vivo.
fixture=r'''
#include <cassert>
#include <cstdio>
constexpr int eACTID_BALL=0x50;
int queries=0,deletes=0,childDeletes=0;
struct CActBase {
  CActBase* m_lpChild=nullptr;
  void SetDelete(CActBase* p){assert(p==this);++deletes;}
  void SetDeleteChild(CActBase* p){assert(p==m_lpChild);++childDeletes;}
};
struct CActMan {
  CActBase* action=nullptr;
  CActBase* GetAction(int id){assert(id==eACTID_BALL);++queries;return action;}
};
CActMan* g_lpActMan=nullptr;
struct CCarriedBall { ~CCarriedBall(); };
''' + match.group() + r'''
int main(){
  {CCarriedBall ball;} // preinit/synthetic dopo uscita: manager assente
  assert(queries==0&&deletes==0&&childDeletes==0);
  CActBase action,child;
  action.m_lpChild=&child;
  CActMan manager;
  g_lpActMan=&manager;
  {CCarriedBall ball;} // manager vivo ma azione non presente
  assert(queries==1&&deletes==0&&childDeletes==0);
  manager.action=&action;
  {CCarriedBall ball;} // conserva il rilascio esatto dell'azione e figli
  assert(queries==2&&deletes==1&&childDeletes==1);
  g_lpActMan=nullptr;
  std::puts("JET2_CARRIED_BALL_SHUTDOWN_HOST PASS: null manager and live action cleanup");
}
'''
with tempfile.TemporaryDirectory() as work:
    src=Path(work)/"test.cpp"
    exe=Path(work)/"test"
    src.write_text(fixture)
    subprocess.run(["g++","-std=c++17","-Wall","-Wextra","-Werror","-fsanitize=undefined",
                    "-fno-sanitize-recover=all",str(src),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
