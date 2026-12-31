#!/usr/bin/env python3
"""Crea bundle V4X reale e catalogo lookup dal report dell'audit.
Richiede audit_listed_shaders.py --keep-compiled e xost host pinned.
"""
import argparse
import hashlib
import importlib.util
import json
import os
import re
from pathlib import Path
import tempfile
import struct
import zlib
from audit_listed_shaders import export_sources,run
from compile_hlsl_xenos import reflect, ShaderError, compile_stage

HERE=Path(__file__).resolve().parent
def sha(data):return hashlib.sha256(data).hexdigest()
def fnv(data):
    h=0xcbf29ce484222325
    for byte in data:h=((h^byte)*0x100000001b3)&0xffffffffffffffff
    return h

def check_full_audit(generated, rows):
    # Un audit vecchio può avere zero errori ma non includere gli shader nuovi.
    expected={key for key,entry in generated.items() if entry["status"]=="ready"}
    passed=[(r["stage"],r["index"]) for r in rows if r["status"]=="xenos-pass"]
    actual=set(passed)
    if len(actual)!=len(passed) or actual!=expected:
        raise ShaderError(f"audit Xenos incompleto o incoerente: mancanti={sorted(expected-actual)[:8]}, "
                          f"extra={sorted(actual-expected)[:8]}, duplicati={len(passed)-len(actual)}")

# Identità guest del primo draw CStage, indipendente dall'ordine in shaderlist.h.
STAGE_PIXEL_KEY=(1,0x71525aef38fb9ce4,0xbdb4bf81,1935)
PROGRESS_VERTEX_KEY=(0,0xcacd664237aa095f,0x6e7d1362,5133)
LIVE_PLAYER_VERTEX_KEYS={
    (0,0x8e83aa3e7e19bdbb,0x20e90cc9,7778),
    (0,0xf7b07a16d7755556,0xb4f001cd,7451),
}

def write_scene_contract(repo,out,samples):
    # Le due sorgenti provengono dall'audit già verificato della lista
    # originale: VS65 (ATTR0/3/9) e PS22 (t0 * diffuse).
    if set(samples)!={"vs","ps"}:raise ShaderError("scene probe: shader reali VS65/PS22 mancanti")
    lines=["// Generato dall'audit Jet2 VS65 / PS22: non modificare."]
    for stage in ("vs","ps"):
        source=samples[stage]
        lines.append(f"static const char jet2_scene_{stage}[] = {{")
        for i in range(0,len(source),16):
            lines.append("  "+", ".join(str(x) for x in source[i:i+16])+",")
        lines.append("};")
    (out/"jet2_scene_sources.h").write_text("\n".join(lines)+"\n")
    device=(repo/"host/device.cpp").read_text()
    snow=(repo/"host/snow.h").read_text()
    constants=re.search(r"constexpr int SNOW_CONSTANTS\s*=\s*\d+\s*;",snow)
    if not constants:raise ShaderError("SNOW_CONSTANTS non trovato")
    # Estrae i veri ABI cbuffer dal sorgente host, invece di duplicare i
    # layout o aggiornare a mano offsets se cambiano.
    def extract(name):
        m=re.search(r"\bstruct\s+"+name+r"\s*\{",device)
        if not m:raise ShaderError("layout mancante: "+name)
        i=m.end();depth=1
        while i<len(device) and depth:
            if device[i]=="{":depth+=1
            if device[i]=="}":depth-=1
            i+=1
        if depth or i>=len(device) or device[i]!=";":
            raise ShaderError("layout non chiuso: "+name)
        return device[m.start():i+1]
    contract=['// ABI veri estratti da host/device.cpp, non modificare.',
              '#pragma once','#include "xd3d.h"','#include <cstddef>',
              'namespace jet2::xbox360::scene_contract {',constants.group(0)]
    contract += [extract(n) for n in ("VertexHeader","FixedConstants","PixelConstants")]
    contract += ["static_assert(sizeof(VertexHeader)==320);",
                 "static_assert(offsetof(FixedConstants,worldViewProjection)==320);",
                 "static_assert(offsetof(FixedConstants,materialDiffuse)==832);",
                 "static_assert(offsetof(PixelConstants,textureScale)==336);",
                 "static_assert(offsetof(PixelConstants,glow)==528);","}"]
    (out/"jet2_scene_constants.h").write_text("\n".join(contract)+"\n")

def material_metadata(bindings,pairing):
    uniforms=0;textures=0;samplers=[255]*4
    for binding,kind in bindings.items():
        b=int(binding)
        if kind=="uniform":
            if b not in (0,1):raise ShaderError("ubo non supportato")
            uniforms|=1<<b
        elif kind=="combined":
            pair=[p for p in pairing if p["binding"]==b]
            if len(pair)!=1 or pair[0]["texture"]!=b-2 or not 2<=b<=5 or not 0<=pair[0]["sampler"]<4:
                raise ShaderError("combined pairing non corrispondente")
            textures|=1<<(b-2);samplers[b-2]=pair[0]["sampler"]
        else:raise ShaderError("descriptor ignoto")
    return uniforms,textures,samplers

def scale_shader_source(n):
    if n not in (1,2,3,4):raise ShaderError("scala non supportata")
    # ScaledCopy originale: ordine dei tap y/x e alpha forzata a 1.
    # Specializziamo n costante per evitare loop e VertexID dinamici.
    lines=["Texture2D t : register(t0); SamplerState s : register(s0);",
           "cbuffer K : register(b1) { float4 k; };",
           "struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };",
           "float4 main(V2P i) : SV_Target {",
           "  float4 c = 0;"]
    for y in range(n):
        for x in range(n):
            lines.append(f"  c += t.Sample(s, i.uv + ((float2({x}, {y}) + 0.5) / {n}.0 - 0.5) * k.xy);")
    lines.append(f"  return float4(c.rgb / {n*n}.0, 1);")
    lines.append("}")
    return ("\n".join(lines)+"\n").encode("utf-8")

def write_lookup(out,entries):
    lines=['// Generato da pack_shader_catalog.py, non modificare.',
           '#include "xenos_shader_lookup.h"','#include "jet2_shader_bundle.h"',
           'const XenosShaderEntry jet2_shader_entries[] = {']
    for e in sorted(entries,key=lambda r:(r["stage"],r["source_hash"],r["source_crc32"],r["source_bytes"])):
        samplers=", ".join(str(s) for s in e["samplers"])
        name=e["symbol"]
        lines.append(f'  {{ UINT64_C(0x{e["source_hash"]:016x}), UINT32_C(0x{e["source_crc32"]:08x}),'
                     f' {e["source_bytes"]}, {e["stage"]}, {e["uniform_mask"]}, {e["texture_mask"]},'
                     f' {{ {samplers} }}, {name}_spirv, {name.upper()}_SPIRV_BYTES }},')
    lines+=['};','const size_t jet2_shader_entry_count = sizeof(jet2_shader_entries)/sizeof(jet2_shader_entries[0]);']
    (out/"jet2_shader_lookup.c").write_text("\n".join(lines)+"\n")

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--repo",type=Path,required=True)
    parser.add_argument("--audit",type=Path,required=True,help="cartella shader_audit.json + compiled/")
    parser.add_argument("--v4x",type=Path,required=True)
    parser.add_argument("--xost",type=Path,required=True)
    parser.add_argument("--out",type=Path,required=True)
    parser.add_argument("--cxx",default="c++")
    parser.add_argument("--limit",type=int,default=0,help="solo smoke, per stage")
    parser.add_argument("--include-present",action="store_true",help="aggiunge il compositore display 720p")
    parser.add_argument("--dxc")
    parser.add_argument("--spirv-val")
    parser.add_argument("--extra-shader-dir",type=Path,help="cartella locale privata: *.vert.hlsl / *.frag.hlsl")
    parser.add_argument("--private-local",action="store_true",help="conferma che input/output non vanno pubblicati")
    args=parser.parse_args()
    if args.extra_shader_dir:
        if not args.private_local or os.getenv("GITHUB_ACTIONS","").lower()=="true":
            raise ShaderError("shader da cattura consentiti solo localmente, mai in GitHub Actions")
        root=args.repo.resolve()
        if args.out.resolve().is_relative_to(root) or args.extra_shader_dir.resolve().is_relative_to(root):
            raise ShaderError("input e output privati devono stare fuori dal checkout pubblico")
        if not args.dxc or not args.spirv_val:
            raise ShaderError("shader extra richiedono DXC e SPIR-V validator")
    args.out.mkdir(parents=True,exist_ok=True)
    spec=importlib.util.spec_from_file_location("v4x_build_shaders",args.v4x/"tools/build_shaders.py")
    v4x=importlib.util.module_from_spec(spec);spec.loader.exec_module(v4x)
    report=json.loads((args.audit/"shader_audit.json").read_text())
    entries=[];shaders=[];sources=[];dedup={};keys={};failures=[];counts={"vs":0,"ps":0};samples={};scene_samples={}
    with tempfile.TemporaryDirectory(prefix="xenos-pack-") as temp:
        tmp=Path(temp);srcdir=tmp/"sources"
        generated={(r["stage"],r["index"]):r for r in export_sources(args.repo.resolve(),args.cxx,tmp,srcdir)}
        if not args.limit:
            check_full_audit(generated,report["shaders"])
        stage_pixel=None
        progress_vertex=None
        for row in report["shaders"]:
            if row["status"]!="xenos-pass":continue
            stage,index=row["stage"],row["index"]
            if args.limit and counts[stage]>=args.limit:continue
            try:
                entry=generated[stage,index]
                source=(srcdir/entry["file"]).read_bytes()
                info=row["spirv"]
                if sha(source)!=info["source_sha256"]:
                    raise ShaderError("source hash: audit non corrisponde al generatore")
                spv=(args.audit/"compiled"/f"{stage}_{index}.spv").read_bytes()
                if sha(spv)!=info["spirv_sha256"]:
                    raise ShaderError("SPIR-V hash: audit non corrisponde")
                _,reflected=reflect(spv,stage,info["pairing"])
                if reflected!={int(k):v for k,v in info["bindings"].items()}:
                    raise ShaderError("reflection non corrisponde")
                u,t,s=material_metadata(reflected,info["pairing"])
                if (stage,index) in (("vs",65),("ps",22)):
                    expected=(1,0) if stage=="vs" else (2,1)
                    if (u,t)!=expected:raise ShaderError("scene probe: binding shader effettivo cambiato")
                    scene_samples[stage]=source
                source_key=(0 if stage=="vs" else 1,fnv(source),zlib.crc32(source),len(source))
                if source_key==STAGE_PIXEL_KEY:
                    if (u,t,s)!=(2,1,[0,255,255,255]):
                        raise ShaderError("CStage: attesi b1, t0 e s0")
                    stage_pixel=source
                if source_key==PROGRESS_VERTEX_KEY:
                    if (u,t,s)!=(1,0,[255,255,255,255]):
                        raise ShaderError("CProgress: atteso solo b0, nessuna texture")
                    progress_vertex=source
                if source_key in LIVE_PLAYER_VERTEX_KEYS and (u,t,s)!=(1,0,[255,255,255,255]):
                    raise ShaderError("CLayeredModel: atteso solo b0, nessuna texture")
                if source_key in keys:
                    if keys[source_key]!=sha(source):raise ShaderError("collisione source")
                    continue
                symbol=dedup.get(spv)
                if symbol is None:
                    symbol=f"jet2_{stage}_{index}"
                    # Usiamo il writer ufficiale del layer perché il container
                    # senza metadata (literals/resources) non basta.
                    container,literals,resources,clip=v4x.lower(args.xost.resolve(),spv,Path(symbol),True,False)
                    shaders.append({"name":symbol,"spirv":spv,"hash":v4x.fnv1a_64(spv),
                        "container":container,"literals":literals,"resources":resources,"clip_planes":clip,"instanced":False})
                    dedup[spv]=symbol
                    sources.append(Path(entry["file"]))
                keys[source_key]=sha(source)
                entries.append({"stage":source_key[0],"index":index,"source_hash":source_key[1],
                    "source_crc32":source_key[2],"source_bytes":source_key[3],"source_sha256":sha(source),
                    "spirv_sha256":sha(spv),"symbol":symbol,"uniform_mask":u,"texture_mask":t,"samplers":s})
                counts[stage]+=1
                samples.setdefault(stage,source)
            except (ShaderError,OSError,KeyError,SystemExit) as exc:
                failures.append({"stage":stage,"index":index,"error":str(exc)})
    if not entries:raise ShaderError("catalogo vuoto: audit con --keep-compiled?")
    if not args.limit:
        if stage_pixel is None or STAGE_PIXEL_KEY not in keys:
            raise ShaderError("pixel shader CStage mancante nel catalogo Xenos")
        # Il probe XEX esistente prova ora il lookup che falliva nel primo draw.
        samples["ps"]=stage_pixel
        if progress_vertex is None or PROGRESS_VERTEX_KEY not in keys:
            raise ShaderError("vertex shader CProgress mancante nel catalogo Xenos")
        samples["vs"]=progress_vertex
        if not LIVE_PLAYER_VERTEX_KEYS.issubset(keys):
            raise ShaderError("vertex shader CLayeredModel live mancante nel catalogo Xenos")
    extra_files=[]
    if args.include_present and not args.limit:
        write_scene_contract(args.repo.resolve(),args.out,scene_samples)
        extra_files += ["jet2_scene_sources.h","jet2_scene_constants.h"]
    if args.include_present:
        if not args.dxc or not args.spirv_val:
            raise ShaderError("--include-present richiede DXC e SPIR-V validator")
        header=["// HLSL compositore sintetico, generato."]
        for stage,name in (("vs","vert"),("ps","frag")):
            path=HERE/f"hlsl_texture.{name}.hlsl"
            source=path.read_bytes()
            words,info=compile_stage(args.dxc,args.spirv_val,source.decode("utf-8"),stage)
            spv=struct.pack("<"+"I"*len(words),*words)
            u,t,s=material_metadata(info["bindings"],info["pairing"])
            symbol=dedup.get(spv)
            if symbol is None:
                symbol=f"jet2_present_{stage}"
                container,literals,resources,clip=v4x.lower(args.xost.resolve(),spv,path,True,False)
                shaders.append({"name":symbol,"spirv":spv,"hash":v4x.fnv1a_64(spv),
                    "container":container,"literals":literals,"resources":resources,"clip_planes":clip,"instanced":False})
                dedup[spv]=symbol
                sources.append(path)
            source_key=(int(stage=="ps"),fnv(source),zlib.crc32(source),len(source))
            if source_key in keys and keys[source_key]!=sha(source):
                raise ShaderError("collisione source compositore")
            if source_key not in keys:
                keys[source_key]=sha(source)
                entries.append({"stage":source_key[0],"index":-1,"source_hash":source_key[1],
                    "source_crc32":source_key[2],"source_bytes":source_key[3],"source_sha256":sha(source),
                    "spirv_sha256":sha(spv),"symbol":symbol,"uniform_mask":u,"texture_mask":t,"samplers":s})
            header.append(f"static const char jet2_present_{stage}[] = {{")
            for i in range(0,len(source),16):
                header.append("  "+", ".join(str(x) for x in source[i:i+16])+",")
            header.append("};")
        for n in (1,2,3,4):
            source=scale_shader_source(n)
            words,info=compile_stage(args.dxc,args.spirv_val,source.decode("utf-8"),"ps")
            spv=struct.pack("<"+"I"*len(words),*words)
            u,t,s=material_metadata(info["bindings"],info["pairing"])
            symbol=dedup.get(spv)
            if symbol is None:
                symbol=f"jet2_scale_ps{n}"
                container,literals,resources,clip=v4x.lower(args.xost.resolve(),spv,Path(symbol),True,False)
                shaders.append({"name":symbol,"spirv":spv,"hash":v4x.fnv1a_64(spv),
                    "container":container,"literals":literals,"resources":resources,"clip_planes":clip,"instanced":False})
                dedup[spv]=symbol
                sources.append(Path(symbol))
            source_key=(1,fnv(source),zlib.crc32(source),len(source))
            if source_key in keys and keys[source_key]!=sha(source):
                raise ShaderError("collisione source scale")
            if source_key not in keys:
                keys[source_key]=sha(source)
                entries.append({"stage":1,"index":-3-n,"source_hash":source_key[1],"source_crc32":source_key[2],
                    "source_bytes":source_key[3],"source_sha256":sha(source),"spirv_sha256":sha(spv),
                    "symbol":symbol,"uniform_mask":u,"texture_mask":t,"samplers":s})
            header.append(f"static const char jet2_scale_ps{n}[] = {{")
            for i in range(0,len(source),16):
                header.append("  "+", ".join(str(x) for x in source[i:i+16])+",")
            header.append("};")
        (args.out/"jet2_present_sources.h").write_text("\n".join(header)+"\n")
        extra_files.append("jet2_present_sources.h")
    private_added=0
    if args.extra_shader_dir:
        folder=args.extra_shader_dir.resolve()
        extra=sorted(set(folder.glob("*.vert.hlsl"))|set(folder.glob("*.frag.hlsl")))
        if not extra or len(extra)>2048:raise ShaderError("numero shader locali fuori limite")
        for path in extra:
            stage="vs" if path.name.endswith(".vert.hlsl") else "ps"
            if path.is_symlink() or path.parent.resolve()!=folder or not path.is_file() or path.stat().st_size>1048576:
                raise ShaderError("file shader locale non regolare o troppo grande")
            try:
                source=path.read_bytes().replace(b"\r\n",b"\n")
                if not source or b"\r" in source or b"\0" in source:
                    raise ShaderError("HLSL locale non testuale/normalizzato")
                source_key=(int(stage=="ps"),fnv(source),zlib.crc32(source),len(source))
                if source_key in keys:
                    if keys[source_key]!=sha(source):raise ShaderError("collisione source locale")
                    continue
                words,info=compile_stage(args.dxc,args.spirv_val,source.decode("utf-8"),stage)
                spv=struct.pack("<"+"I"*len(words),*words)
                u,t,s=material_metadata(info["bindings"],info["pairing"])
                symbol=dedup.get(spv)
                if symbol is None:
                    symbol=f"jet2_private_{stage}_{private_added}"
                    container,literals,resources,clip=v4x.lower(args.xost.resolve(),spv,path,True,False)
                    shaders.append({"name":symbol,"spirv":spv,"hash":v4x.fnv1a_64(spv),
                        "container":container,"literals":literals,"resources":resources,"clip_planes":clip,"instanced":False})
                    dedup[spv]=symbol
                    sources.append(path)
                keys[source_key]=sha(source)
                entries.append({"stage":source_key[0],"index":-2,"source_hash":source_key[1],
                    "source_crc32":source_key[2],"source_bytes":source_key[3],"source_sha256":sha(source),
                    "spirv_sha256":sha(spv),"symbol":symbol,"uniform_mask":u,"texture_mask":t,"samplers":s})
                private_added+=1
            except (ShaderError,OSError,UnicodeError,KeyError,SystemExit) as exc:
                failures.append({"stage":stage,"index":-2,"error":str(exc)})
    v4x.write_outputs(args.out/"jet2_shader_bundle",shaders,sources,"v4x_shader_bundle")
    write_lookup(args.out,entries)
    sample_lines=["// Generato; due HLSL reali per verificare lookup e identity."]
    for stage in ("vs","ps"):
        if stage not in samples:raise ShaderError("sample stage mancante")
        data=samples[stage]
        # array char, evita interpretazione escape e terminatori impliciti
        sample_lines.append(f"static const char sample_{stage}[] = {{")
        for i in range(0,len(data),16):sample_lines.append("  "+", ".join(str(x) for x in data[i:i+16])+",")
        sample_lines.append("};")
    (args.out/"jet2_shader_pack_sample.h").write_text("\n".join(sample_lines)+"\n")
    manifest={"summary":{"entries":len(entries),"unique_spirv":len(shaders),"stages":counts,"failures":len(failures)},
              "audit_sha256":sha((args.audit/"shader_audit.json").read_bytes()),
              "tools":report["tools"],"present":bool(args.include_present),
              "private_capture":bool(args.extra_shader_dir),"private_added":private_added,
              "pins":{"v4x":run(["git","-C",args.v4x,"rev-parse","HEAD"]).strip(),
                      "xsdk":run(["git","-C",args.xost.parent,"rev-parse","HEAD"]).strip()},
              "files":{f:sha((args.out/f).read_bytes()) for f in ["jet2_shader_bundle.c","jet2_shader_bundle.h","jet2_shader_lookup.c","jet2_shader_pack_sample.h"]+extra_files},
              "entries":entries,"failures":failures}
    (args.out/"jet2_shader_pack_manifest.json").write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")
    print(json.dumps(manifest["summary"],indent=2))
    return int(bool(failures))
if __name__=="__main__":
    raise SystemExit(main())
