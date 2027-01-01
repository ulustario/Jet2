#!/usr/bin/env python3
"""Prima prova grind: geometria e pose inventate, nessun asset commerciale."""
import argparse
import json
from pathlib import Path
from generate_boot_title_live_story import generate as generate_live,digest
from generate_live_stage import live_stage_bin
from generate_boot_title_movement import movement_shared
from generate_live_grind_fixture import grind_stage_bin,grind_shared_bin,LONG_RAIL_POINTS
MARKER=b'JET2_TITLE_GRIND_FIXTURE_V1\n'

def generate(base):
    generate_live(base);fixture=base/'fixture'
    changes={'Media/Stage/Stg10_.bin':(live_stage_bin(),grind_stage_bin(LONG_RAIL_POINTS)),
             'Media/Player/SSizeCom.bin':(movement_shared(),grind_shared_bin())}
    files={}
    for name,(expected,payload) in changes.items():
        path=fixture/name
        if path.read_bytes()!=expected:raise ValueError('unexpected prior fixture: '+name)
        path.write_bytes(payload);files[name]=digest(payload)
    for p in base.glob('*_manifest.json'):
        m=json.loads(p.read_text());dirty=False
        for name,value in files.items():
            if name in m.get('files',{}):m['files'][name]=value;dirty=True
        if dirty:p.write_text(json.dumps(m,indent=2,sort_keys=True)+'\n')
    name='synthetic_title_grind.id'
    with (fixture/name).open('xb') as f:f.write(MARKER)
    files[name]=digest(MARKER)
    m={'schema':1,'synthetic':True,'goal':'original live port2 enters and traverses owned stage rail before natural CMD77','points':LONG_RAIL_POINTS,'files':files}
    with (base/'synthetic_title_grind_manifest.json').open('x') as f:f.write(json.dumps(m,indent=2,sort_keys=True)+'\n')
    print('JET2_TITLE_GRIND_FIXTURE',sum(x['bytes'] for x in files.values()))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--out',required=True,type=Path);generate(p.parse_args().out.resolve())
