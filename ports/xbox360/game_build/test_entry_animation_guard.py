#!/usr/bin/env python3
"""Compare extracted original EntryAnimation with native staged variant."""
import argparse
import importlib.util
import subprocess
import tempfile
from pathlib import Path

def method(text):
    start=text.index("Motion * CPlayer::EntryAnimation(int animationId, int ignoreTired) {")
    depth=0
    opened=False
    for i in range(start,len(text)):
        if text[i]=="{":depth+=1;opened=True
        elif text[i]=="}":
            depth-=1
            if opened and depth==0:return text[start:i+1]
    raise ValueError("incomplete EntryAnimation")

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo",required=True,type=Path)
    parser.add_argument("--source",required=True,type=Path)
    args=parser.parse_args()
    helper=args.repo/"ports/xbox360/native32_endian.py"
    spec=importlib.util.spec_from_file_location("native32_endian",helper)
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    raw=args.source.read_bytes()
    staged=module.apply_native32_endian("JSRF/Player/PlayerStateTables.cpp",raw,args.repo)
    old=method(raw.decode("utf-8").replace("\r\n","\n"))
    new=method(staged.decode("utf-8").replace("\r\n","\n"))
    anchor="Motion * CPlayer::EntryAnimation(int animationId, int ignoreTired) {"
    assert new==old.replace(anchor,anchor+"\n\tif (ignoreTired != 0) return this->animationFiles[g_playerAnimEntries[animationId].fileIndex];")
    program=r'''
#include <cassert>
#include <cstdio>
struct Motion{int id;};
struct Stats{int tiredStamina;};
struct Entry{int fileIndex,tiredFileIndex;};
Entry g_playerAnimEntries[3]={{1,2},{2,-1},{0,1}};
struct CPlayer {
    int stamina,tiredTimer;
    Stats* stats;
    Motion* animationFiles[3];
    Motion* EntryAnimation(int,int);
    Motion* Original(int,int);
};
''' + old.replace("CPlayer::EntryAnimation","CPlayer::Original") + "\n" + new + r'''
int main(){
    Stats stats{10};Motion motions[3]{{0},{1},{2}};
    CPlayer p{};
    p.stats=&stats;for(unsigned i=0;i<3;++i)p.animationFiles[i]=&motions[i];
    for(int id=0;id<3;++id)for(int stamina=-1;stamina<22;++stamina)
      for(int tired=-1;tired<3;++tired)for(int ignore=-1;ignore<3;++ignore){
        p.stamina=stamina;p.tiredTimer=tired;
        assert(p.EntryAnimation(id,ignore)==p.Original(id,ignore));
      }
    // With ignoreTired the constructor needs no tired-related field read.
    p.stats=nullptr;
    for(int id=0;id<3;++id)assert(p.EntryAnimation(id,1)==p.animationFiles[g_playerAnimEntries[id].fileIndex]);
    std::puts("JET2_ENTRY_ANIMATION_GUARD PASS: identical initialized selection, bypass unused tired reads only");
}
'''
    with tempfile.TemporaryDirectory() as tmp:
        cpp=Path(tmp)/"test.cpp";exe=Path(tmp)/"test"
        cpp.write_text(program)
        subprocess.run(["g++","-std=c++17","-Wall","-Wextra","-Werror","-fsanitize=undefined",str(cpp),"-o",str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
if __name__=="__main__":main()
