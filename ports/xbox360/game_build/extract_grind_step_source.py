#!/usr/bin/env python3
"""Materializza la funzione stock LoadGrindPathStep e la sua tabella di stati."""
import argparse
from pathlib import Path


def extract(source):
    signature='void CPlayer::LoadGrindPathStep() {'
    table='UINT g_grindPathAnimations[0x20] = {'
    if source.count(signature)!=1 or source.count(table)!=1:raise ValueError('unexpected pinned source')
    start=source.index(signature);brace=source.index('{',start);end=brace+1;depth=1
    while depth and end<len(source):
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    if depth:raise ValueError('unclosed original function')
    at=source.index(table);table_end=source.index('};',at)+2
    prefix='''using UINT=unsigned;
struct GrindPathRow { float values[12]; };
struct CPlayer { UINT currentAnimation=0; int facingBackwards=0; GrindPathRow* grindPathRows=nullptr; float pathStep=0,pathLookahead=0; void LoadGrindPathStep(); };
#define ABS(x) ((x)<0?-(x):(x))
'''
    return prefix+source[at:table_end]+'\n'+source[start:end]+'\n#undef ABS\n'

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('source',type=Path);p.add_argument('--out',required=True,type=Path);a=p.parse_args()
    a.out.write_text(extract(a.source.read_text()))
