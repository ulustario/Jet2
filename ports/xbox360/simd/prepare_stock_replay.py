#!/usr/bin/env python3
"""Estrae dal vero staging il percorso deterministico stock (nessun asset).

Il gate isola i confini missione/musica/azione e il replay input; non
ricostruisce i corpi di CPlayDemo e non pretende di eseguire il gameplay.
"""
import argparse
import re
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT))
sys.dont_write_bytecode=True
import build

def exactly(pattern,source,label):
    found=list(re.finditer(pattern,source,re.M))
    if len(found)!=1:raise RuntimeError(f"{label}: {len(found)} matches")
    return found[0].group()

def aggregate(source,kind,name):
    return exactly(r"^"+kind+r" "+re.escape(name)+r"\b[^\n]*\{[\s\S]*?^\};",source,name)

def function(source,name):
    found=[source[a:b] for n,a,b in build.functions(source) if n==name]
    if len(found)!=1:raise RuntimeError(f"{name}: {len(found)} bodies")
    return found[0]

def constructor(source,name):
    return exactly(r"^"+name+r"::"+name+r"\([^\n]*\) : [^\n]*\{[\s\S]*?^\}",source,name+" constructor")

def generate(staged):
    def read(rel):return (staged/rel).read_text(encoding="latin1")
    act_header=read("JSRF/Event/Action.hpp")
    demo_header=read("JSRF/Menu/CUncoveredPauseMenu.hpp")
    player_header=read("JSRF/Player/CPlayer.hpp")
    files_header=read("JSRF/Files/Files.hpp")
    types="\n\n".join([aggregate(act_header,"enum",n) for n in ("eACTID","eACTFLAG","eGLOBAL")]+
      [aggregate(files_header,"enum","eFILETYPE"),
       "struct CameraAnim;struct PlayerStart;",
       aggregate(player_header,"struct","InputRecord")]+
      [aggregate(demo_header,"struct",n) for n in ("DemoCameraPose","DemoCamEntry","DemoEntry","DemoFile","LoadedDemo")])
    camera=aggregate(demo_header,"struct","CDemoCamera")
    # Solo creazione camera: l'animazione/draw appartengono al test del
    # renderer e non sono simulate da metodi fittizi.
    camera=camera.replace("\tvirtual void Exec0Default();","").replace("\tvirtual void DrawListDefault(unsigned phase);","")
    classes=camera+"\n"+aggregate(demo_header,"struct","CPlayDemo")
    demo=read("JSRF/Files/CPlayDemo.cpp")
    play=function(demo,"CPlayDemo::Exec0Default")
    cast="(DWORD)this->file->entries[this->index].players[i]"
    if play.count(cast)!=1:raise RuntimeError("CPlayDemo key record pointer anchor")
    # PPC32 conserva lo stesso cast/valore del codice staged. Solo audit
    # LP64: cast esplicito via uintptr_t, non usare mai il valore come ptr.
    original_line="\t\t\tg_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_KEYRECORD_BASE + i), "+cast+");"
    if play.count(original_line)!=1:raise RuntimeError("CPlayDemo pointer statement")
    play=play.replace(original_line,
        "#if UINTPTR_MAX == UINT32_MAX\n"+original_line+"\n#else\n"+
        original_line.replace(cast,"(DWORD)(uintptr_t)this->file->entries[this->index].players[i]")+"\n#endif")
    input_body=function(read("JSRF/Input/CPlayerInput.cpp"),"CPlayerInput::Exec0Default")
    a=input_body.index("\tcase 1: {\n\t\tif (this->atRecordStart)")
    b=input_body.index("\n\t}\n\t}\n\tthis->stickAngle",a)+len("\n\t}\n\t}")
    replay_switch=input_body[a:b]
    c=input_body.index("\tthis->stickAngle = input.stickAngle;",b)
    d=input_body.index("\n\tCPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->childActID);",c)
    edge_mapping=input_body[c:d]
    ending="\tthis->skipInput = FALSE;\n\tthis->lastInput = input;"
    if input_body.count(ending)!=1:raise RuntimeError("CPlayerInput last-input anchor")
    replay="void CPlayerInput::ReplayTick(){\n\tInputRecord input{};\n\tthis->buttonMask=0;\n\tswitch(this->state){\n"+replay_switch+"\n"+edge_mapping+"\n"+ending+"\n}"
    frame=function(read("JSRF/Event/ActMan.cpp"),"CActMan::RunFrame")
    if any(n in frame for n in ("TickRateBegin","HostNetTick","SnowTick","g_tick60")):
        raise RuntimeError("Il gate deve usare il RunFrame stock, non l'overlay desktop")
    a=frame.index("\tif (m_bCoveredPauseNextFrame)")
    tick_end="\tthis->ActionExec();\n\tHostStockLogicTick();"
    if frame.count(tick_end)!=1:raise RuntimeError("ActionExec non unico")
    b=frame.index(tick_end,a)+len(tick_end)
    counters="\tthis->m_dwFrameCount++;\n\tthis->m_dwAnimFrame++;"
    if frame.count(counters)!=1:raise RuntimeError("Contatori originali frame")
    tick="void FixtureActMan::LogicTick(){\n"+frame[a:b]+"\n"+counters+"\n}"
    source="\n\n".join([constructor(demo,"CDemoCamera"),function(demo,"CDemoCamera::~CDemoCamera"),
      constructor(demo,"CPlayDemo"),function(demo,"CPlayDemo::~CPlayDemo"),play,replay,tick])
    return {"stock_replay_types.inc":types+"\n","stock_replay_demo_classes.inc":classes+"\n",
            "stock_replay_original.inc":source+"\n"}

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prepared",required=True,type=Path,help="Directory prepare_game.py")
    parser.add_argument("--out",required=True,type=Path)
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    for name,source in generate(args.prepared/"src").items():
        (args.out/name).write_text(source,encoding="latin1")
if __name__=="__main__":main()
