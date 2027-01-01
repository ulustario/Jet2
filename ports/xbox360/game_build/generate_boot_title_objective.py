#!/usr/bin/env python3
"""Una sola regione piano artificiale per l'obiettivo stock CMD92/listener1/CMD93."""
import argparse,json,struct
from pathlib import Path
from generate_boot_title_live_story import generate as generate_live, live_mission,digest
from generate_boot_character_script import flag
MARKER=b"JET2_TITLE_OBJECTIVE_FIXTURE_V1\n"
CREATED,HIT,FREED=0x1B8,0x1B9,0x1BA
PLANE=((-2.,-1.,-.25),(2.,-1.,-.25),(2.,2.,-.25),(-2.,2.,-.25))
def mission():
    a=bytearray(live_mission())
    plane=len(a);a.extend(struct.pack("<12f",*(v for p in PLANE for v in p)));struct.pack_into("<II",a,0x64,plane,1)
    old,count=struct.unpack_from("<II",a,0x184);assert count==8
    cmds=[bytes(a[old+i*0x54:old+(i+1)*0x54]) for i in range(count)]
    def emit(at,op,args,cond,writes):
        for field,items in ((0,cond),(8,writes)):
            off=len(a);a.extend(struct.pack("<"+"I"*len(items),*items));struct.pack_into("<II",a,at+field,off,len(items))
        struct.pack_into("<I",a,at+16,op);struct.pack_into("<"+"i"*len(args),a,at+20,*args)
    off=len(a);a.extend(bytes(10*0x54));struct.pack_into("<II",a,0x184,off,10)
    for i,rec in enumerate(cmds):
        dest=(0,1,3,4,6,7,8,9)[i];a[off+dest*0x54:off+(dest+1)*0x54]=rec
    emit(off+2*0x54,92,[0],[flag(0x1B1,True),flag(CREATED,False)],[flag(CREATED,True)])
    # Spawn only after real region registered. Removal only after actual listener.
    def additional_condition(cmd,extra):
        prev,n=struct.unpack_from("<II",a,cmd);data=bytes(a[prev:prev+4*n])+struct.pack("<I",flag(extra,True));p=len(a);a.extend(data);struct.pack_into("<II",a,cmd,p,n+1)
    additional_condition(off+3*0x54,CREATED)
    emit(off+5*0x54,93,[0],[flag(0x1B3,True),flag(HIT,True),flag(FREED,False)],[flag(FREED,True)])
    additional_condition(off+6*0x54,FREED)
    listener=len(a);a.extend(bytes(0x54));struct.pack_into("<II",a,0x17C,listener,1)
    emit(listener,1,[0,0,0],[flag(CREATED,True),flag(HIT,False),flag(FREED,False)],[flag(HIT,True)])
    return bytes(a)
def generate(base):
    generate_live(base);f=base/"fixture";rel="Media/Mission/mssn0101.bin";a=mission();assert (f/rel).read_bytes()==live_mission();(f/rel).write_bytes(a)
    for p in base.glob("*_manifest.json"):
        m=json.loads(p.read_text())
        if rel in m.get("files",{}):m["files"][rel]=digest(a);p.write_text(json.dumps(m,indent=2,sort_keys=True)+"\n")
    (f/"synthetic_title_objective.id").write_bytes(MARKER)
    (base/"synthetic_title_objective_manifest.json").write_text(json.dumps({"schema":1,"synthetic":True,"region_count":1,"plane":PLANE,"flags":[CREATED,HIT,FREED],"files":{rel:digest(a),"synthetic_title_objective.id":digest(MARKER)}},indent=2,sort_keys=True)+"\n")
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--out",required=True,type=Path);generate(p.parse_args().out.resolve())
