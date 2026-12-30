#!/usr/bin/env python3
"""Genera fixture HLSL sintetica (nessun dato gioco) per vero gpu::Device."""
import argparse
import importlib.util
import struct
from pathlib import Path
import zlib
from compile_hlsl_xenos import compile_stage,ShaderError
from pack_shader_catalog import fnv,material_metadata,write_lookup,scale_shader_source
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--dxc",required=True)
    parser.add_argument("--spirv-val",required=True)
    parser.add_argument("--v4x",type=Path,required=True)
    parser.add_argument("--xost",type=Path,required=True)
    parser.add_argument("--out",type=Path,required=True)
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    spec=importlib.util.spec_from_file_location("v4x_build_shaders",args.v4x/"tools/build_shaders.py")
    v4x=importlib.util.module_from_spec(spec);spec.loader.exec_module(v4x)
    entries=[];shaders=[];paths=[];sample=["// Fixture HLSL originale, generata."]
    here=Path(__file__).resolve().parent
    for stage,name in (("vs","vert"),("ps","frag")):
        path=here/f"hlsl_texture.{name}.hlsl";source=path.read_bytes()
        words,info=compile_stage(args.dxc,args.spirv_val,source.decode("utf-8"),stage)
        u,t,s=material_metadata(info["bindings"],info["pairing"])
        if (u,t)!=((0,0) if stage=="vs" else (2,1)):
            raise ShaderError("layout fixture inattesa")
        spv=struct.pack("<"+"I"*len(words),*words)
        symbol=f"device_fixture_{stage}"
        container,literals,resources,clip=v4x.lower(args.xost.resolve(),spv,path,True,False)
        shaders.append({"name":symbol,"spirv":spv,"hash":v4x.fnv1a_64(spv),
            "container":container,"literals":literals,"resources":resources,"clip_planes":clip,"instanced":False})
        paths.append(path)
        entries.append({"stage":int(stage=="ps"),"index":0,"source_hash":fnv(source),
            "source_crc32":zlib.crc32(source),"source_bytes":len(source),"symbol":symbol,
            "uniform_mask":u,"texture_mask":t,"samplers":s})
        sample.append(f"static const char sample_{stage}[] = {{")
        for i in range(0,len(source),16):
            sample.append("  "+", ".join(str(x) for x in source[i:i+16])+",")
        sample.append("};")
    scale=[]
    for n in (1,2,3,4):
        source=scale_shader_source(n)
        words,info=compile_stage(args.dxc,args.spirv_val,source.decode("utf-8"),"ps")
        u,t,s=material_metadata(info["bindings"],info["pairing"])
        spv=struct.pack("<"+"I"*len(words),*words)
        symbol=f"scale_fixture_ps{n}"
        container,literals,resources,clip=v4x.lower(args.xost.resolve(),spv,Path(symbol),True,False)
        shaders.append({"name":symbol,"spirv":spv,"hash":v4x.fnv1a_64(spv),
            "container":container,"literals":literals,"resources":resources,"clip_planes":clip,"instanced":False})
        paths.append(Path(symbol))
        entries.append({"stage":1,"index":-n,"source_hash":fnv(source),"source_crc32":zlib.crc32(source),
            "source_bytes":len(source),"symbol":symbol,"uniform_mask":u,"texture_mask":t,"samplers":s})
        scale.append(f"static const char jet2_scale_ps{n}[] = {{")
        for i in range(0,len(source),16):scale.append("  "+", ".join(str(x) for x in source[i:i+16])+",")
        scale.append("};")
    v4x.write_outputs(args.out/"jet2_shader_bundle",shaders,paths,"v4x_shader_bundle")
    write_lookup(args.out,entries)
    (args.out/"jet2_shader_pack_sample.h").write_text("\n".join(sample)+"\n")
    (args.out/"jet2_present_sources.h").write_text("\n".join(sample).replace("sample_vs","jet2_present_vs").replace("sample_ps","jet2_present_ps")+"\n"+"\n".join(scale)+"\n")
    print("XENON DEVICE FIXTURE: offline native HLSL shaders=6")
if __name__=="__main__":main()
