#!/usr/bin/env python3
"""Regressione PSB0: usa le 11 dichiarazioni raw del submodule pinned, non dati disco."""
import argparse
import pathlib
import re
import struct
import subprocess
import tempfile

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--repo",type=pathlib.Path,default=pathlib.Path(__file__).resolve().parents[2])
    parser.add_argument("--cxx",default="g++")
    args=parser.parse_args()
    root=args.repo.resolve()
    text=(root/"Jet2Decomp/src/JSRF/Effect/ModelShaders.cpp").read_text(encoding="latin1")
    rows=re.findall(r"BYTE g_pixelProgram(\d+)\[(244|248)\]\s*=\s*\{([^}]+)\};",text)
    assert len(rows)==11 and {int(i) for i,_,_ in rows}==set(range(11))
    fixture=['#include "Xbox360PixelShader.hpp"','#include <cassert>','#include <cstring>','#include <cstdio>',
             'using namespace jet2::xbox360::graphics;','int main(){']
    for i,declared,body in sorted(rows,key=lambda x:int(x[0])):
        raw=bytes(int(token.strip(),0) for token in body.split(",") if token.strip())
        assert len(raw)<=int(declared) and raw[:4]==b"PSB0"
        raw=raw.ljust(int(declared),b"\x00")
        expected=struct.unpack("<60I",raw[4:244])
        fixture.append('{ const unsigned char raw[]={'+','.join(str(v) for v in raw)+'};')
        fixture.append('const std::uint32_t expected[]={'+','.join(str(v)+'u' for v in expected)+'};')
        fixture.append('std::uint32_t out[pixel_shader_words]{}; assert(decode_pixel_shader_blob(raw,sizeof raw,out));')
        fixture.append('for(std::size_t n=0;n<pixel_shader_words;++n)assert(out[n]==expected[n]);')
        fixture.append('unsigned char unaligned[sizeof raw+1]; memcpy(unaligned+1,raw,sizeof raw);')
        fixture.append('assert(decode_pixel_shader_blob(unaligned+1,sizeof raw,out)); for(std::size_t n=0;n<pixel_shader_words;++n)assert(out[n]==expected[n]);')
        fixture.append('for(std::size_t n=0;n<pixel_shader_blob_bytes;++n){assert(!decode_pixel_shader_blob(raw,n,out));}')
        fixture.append('unaligned[1]=0; assert(!decode_pixel_shader_blob(unaligned+1,sizeof raw,out));')
        fixture.append('for(std::size_t n=0;n<pixel_shader_words;++n)assert(out[n]==expected[n]); }')
    fixture.append('std::puts("JET2_PSB0 PASS: 11 original blobs, all 660 LE words, unaligned and bounded malformed rejection");}')
    with tempfile.TemporaryDirectory(prefix="jet2-psb0-") as work:
        source=pathlib.Path(work)/"test.cpp"; source.write_text("\n".join(fixture))
        binary=pathlib.Path(work)/"test"
        subprocess.run([args.cxx,"-std=c++17","-Wall","-Wextra","-Werror","-fsanitize=undefined",
                        "-fno-sanitize-recover=all","-I"+str(root/"src/MUSASHI"),str(source),"-o",str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
if __name__=="__main__":main()
