#!/usr/bin/env python3
"""Porta il subset HLSL con image/sampler statici a SPIR-V 1.0 per Xenos.
Non cambia i sorgenti del renderer PC; rifiuta i resource pattern non dimostrati.
"""
import argparse
import hashlib
import json
import re
import struct
import subprocess
import tempfile
from pathlib import Path

class ShaderError(ValueError):
    pass

def mask_comments(source):
    # Mantiene gli offset, anche con commenti multilinea/stringhe.
    def blank(m):
        return "".join("\n" if c=="\n" else " " for c in m[0])
    return re.sub(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\])*"',blank,source)

IDENT=r"[A-Za-z_]\w*"
DECL=re.compile(r"\b(Texture(?:2D|3D|Cube)(?:\s*<\s*[^<>;]+\s*>)?|SamplerState)\s+("+IDENT+r")\s*:\s*register\s*\(\s*([ts])(\d+)\s*\)\s*;")
REGISTER=re.compile(r"\bregister\s*\(\s*([btsu])(\d+)(?:\s*,\s*space(\d+))?\s*\)")
SAMPLE=re.compile(r"\b("+IDENT+r")\s*\.\s*(Sample(?:Level|Bias|Grad)?)\s*\(\s*("+IDENT+r")\s*,")

def annotate(source):
    mask=mask_comments(source)
    if "vk::combinedImageSampler" in mask or "vk::binding" in mask:
        raise ShaderError("annotazioni Vulkan già presenti: non applicare due volte")
    declarations={}
    occupied=set()
    for m in DECL.finditer(mask):
        kind,name,reg,num=m.groups()
        num=int(num)
        if (reg=="t")!=(kind.startswith("Texture")) or name in declarations or (reg,num) in occupied:
            raise ShaderError("dichiarazione ambigua: "+name)
        occupied.add((reg,num))
        declarations[name]=(reg,num,m.start(),m.end())
    for reg in REGISTER.finditer(mask):
        kind,num,space=reg.groups()
        if space not in (None,"0"):
            raise ShaderError("register space diverso da 0")
        if kind=="b":
            if int(num)>1:
                raise ShaderError("solo b0/b1 uniform buffer")
        elif kind in ("t","s"):
            if not any(start<=reg.start()<end for _,_,start,end in declarations.values()):
                raise ShaderError("texture/sampler dichiarato con sintassi non supportata")
        else:
            raise ShaderError("UAV non supportata")
    # Calcola le coppie reali dalle chiamate, non dal numero del registro sampler.
    pairs={}
    allowed={}
    for m in SAMPLE.finditer(mask):
        texture,op,sampler=m.groups()
        if texture not in declarations or sampler not in declarations:
            raise ShaderError("pairing non statico: "+m[0])
        tr,tex,_,_=declarations[texture]
        sr,sam,_,_=declarations[sampler]
        if tr!="t" or sr!="s" or tex>3 or sam>3:
            raise ShaderError("solo t0..3 e s0..3 per questo gate")
        if texture in pairs and pairs[texture]!=sampler:
            raise ShaderError("più sampler per texture: "+texture)
        pairs[texture]=sampler
        allowed.setdefault(texture,set()).add(m.start(1))
        allowed.setdefault(sampler,set()).add(m.start(3))
    # Ogni riferimento a un identificatore noto deve essere la dichiarazione
    # o una chiamata validata. Load/GetDimensions/Gather/parametri ecc. bloccati.
    edits=[]
    bindings=[]
    for m in SAMPLE.finditer(mask):
        texture,_,sampler=m.groups()
        alias=f"jet2_xenos_sampler_t{declarations[texture][1]}"
        if re.search(r"\b"+alias+r"\b",mask):
            raise ShaderError("alias sampler già esistente")
        edits.append((m.start(3),m.end(3),alias))
    for name,(reg,num,start,end) in declarations.items():
        for use in re.finditer(r"\b"+re.escape(name)+r"\b",mask):
            if start<=use.start()<end or use.start() in allowed.get(name,set()):
                continue
            raise ShaderError(f"uso fuori dal subset combined: {name} a offset {use.start()}")
        partner=pairs.get(name) if reg=="t" else None
        if not partner:
            # Jet2 dichiara sempre quattro sampler, anche se non usati.
            edits.append((start,end,""))
            continue
        binding=num+2
        attr=f"[[vk::combinedImageSampler]][[vk::binding({binding}, 0)]] "
        edits.append((start,start,attr))
        # Un sampler logico può essere associato a più texture. Le copie
        # della dichiarazione sono distinte, il descriptor conserva sN.
        edits.append((end,end,"\n"+attr+f"SamplerState jet2_xenos_sampler_t{num};"))
        bindings.append({"texture":num,"sampler":declarations[partner][1],"binding":binding})
    for start,end,replacement in sorted(edits,reverse=True):
        source=source[:start]+replacement+source[end:]
    return source,sorted(bindings,key=lambda b:b["binding"])

# Validazione supplementare al tool SPIRV-Tools: il tipo reale di ogni
# descriptor deve appartenere al subset accettato da V4X.
def reflect(data,stage,plan):
    if len(data)%4 or len(data)<20:
        raise ShaderError("SPIR-V troncato")
    words=struct.unpack("<"+"I"*(len(data)//4),data)
    if words[0]!=0x07230203 or words[1]!=0x00010000:
        raise ShaderError("richiesto SPIR-V 1.0 little-endian")
    types={}
    variables=[]
    decorations={}
    entries=[]
    cursor=5
    while cursor<len(words):
        count=words[cursor]>>16
        op=words[cursor]&0xffff
        if not count or cursor+count>len(words):
            raise ShaderError("istruzione SPIR-V non valida")
        a=words[cursor+1:cursor+count]
        if op==15:
            entries.append(a[0]) # execution model
        elif op in (25,26,27,28,29,30,32):
            types[a[0]]=(op,a[1:])
        elif op==59:
            variables.append((a[1],a[0],a[2]))
        elif op==71:
            decorations.setdefault(a[0],{})[a[1]]=a[2:]
        cursor+=count
    if entries!=[0 if stage=="vs" else 4]:
        raise ShaderError("execution model errato")
    found={}
    expected={b["binding"] for b in plan}
    for var,ptr,storage in variables:
        if storage not in (0,2,12):
            continue
        d=decorations.get(var,{})
        if 33 not in d or 34 not in d or d[34]!=(0,):
            raise ShaderError("descriptor senza binding/set 0")
        binding=d[33][0]
        if binding in found:
            raise ShaderError("binding duplicato")
        pt,args=types.get(ptr,(0,()))
        if pt!=32 or len(args)!=2 or args[0]!=storage:
            raise ShaderError("puntatore descriptor non valido")
        target_type,params=types.get(args[1],(0,()))
        if storage==0 and target_type==27 and binding in expected:
            found[binding]="combined"
        elif storage==2 and target_type==30 and binding in (0,1) and 2 in decorations.get(args[1],{}):
            found[binding]="uniform"
        else:
            raise ShaderError(f"tipo descriptor non supportato: binding {binding}, storage {storage}, tipo {target_type}")
    return words,found

# GLSL.std.450 #80 NMax prefers the non-NaN operand. SM3 Xenos MAX
# is ordered GE(a,b)?a:b (Canary dxbc_shader_translator_alu.cc), hence
# a finite literal in slot b makes MAX exactly NMax for IEEE values.
# Do not convert arbitrary NMax or commute first-slot zero (signed zero).
def lower_literal_nmax(data):
    if len(data)%4 or len(data)<20:
        raise ShaderError("SPIR-V troncato")
    words=list(struct.unpack("<"+"I"*(len(data)//4),data))
    if words[0]!=0x07230203 or words[1]!=0x00010000:
        raise ShaderError("richiesto SPIR-V 1.0")
    instructions=[]
    at=5
    while at<len(words):
        count=words[at]>>16
        op=words[at]&0xffff
        if not count or at+count>len(words):
            raise ShaderError("istruzione SPIR-V non valida")
        instructions.append((at,op,words[at+1:at+count]))
        at+=count
    glsl=set()
    f32=set()
    vectors={}
    constants={}
    for at,op,a in instructions:
        if op==11: # OpExtInstImport
            name=struct.pack("<"+"I"*(len(a)-1),*a[1:]).split(b"\0",1)[0]
            if name==b"GLSL.std.450":glsl.add(a[0])
        elif op==22 and len(a)==2 and a[1]==32:
            f32.add(a[0])
        elif op==23 and len(a)==3 and a[1] in f32 and 2<=a[2]<=4:
            vectors[a[0]]=a[2]
        elif op==43 and len(a)==3 and a[0] in f32: # scalar OpConstant
            bits=a[2]
            exponent=bits>>23&255
            if exponent!=255 and (exponent or not bits&0x7fffff):
                constants[a[1]]=(a[0],(bits,)) # normale finito o zero
        elif op==44 and a[0] in vectors and len(a)==2+vectors[a[0]]:
            if all(component in constants and constants[component][0] in f32 for component in a[2:]):
                constants[a[1]]=(a[0],tuple(constants[component][1][0] for component in a[2:]))
        elif op==46 and len(a)==2:
            if a[0] in f32:constants[a[1]]=(a[0],(0,))
            if a[0] in vectors:constants[a[1]]=(a[0],(0,)*vectors[a[0]])
    changes=[]
    for at,op,a in instructions:
        if op!=12 or len(a)<4 or a[2] not in glsl or a[3]!=80:
            continue
        if len(a)!=6 or (a[0] not in f32 and a[0] not in vectors):
            raise ShaderError("NMax non float32/scalar-vector")
        typ,result,_,_,first,second=a
        literal=constants.get(second)
        swapped=False
        if not literal or literal[0]!=typ:
            literal=constants.get(first)
            if not literal or literal[0]!=typ:
                raise ShaderError(f"NMax %{result}: nessun literal finito dimostrato")
            if any((v&0x7fffffff)==0 for v in literal[1]):
                # SPIR-V 1.0 NMax ties return x, so swapping first-slot zero
                # with runtime x can alter sign. Do not silently relax.
                raise ShaderError(f"NMax %{result}: primo literal zero, swap signed-zero non dimostrato")
            first,second=second,first
            swapped=True
        words[at+4]=40 # same ext set, FMax
        words[at+5]=first
        words[at+6]=second
        changes.append({"result_id":result,"from":"NMax","to":"FMax",
                        "finite_literal_id":second,"swapped":swapped,
                        "literal_bits":[f"{v:08x}" for v in literal[1]]})
    return struct.pack("<"+"I"*len(words),*words),changes

def compile_stage(dxc,val,source,stage):
    converted,plan=annotate(source)
    with tempfile.TemporaryDirectory(prefix="xenos-hlsl-") as tmp:
        src=Path(tmp)/"stage.hlsl";dst=Path(tmp)/"stage.spv"
        src.write_text(converted)
        args=[dxc,"-E","main","-T",stage+"_6_0","-spirv","-fvk-use-dx-layout",
              "-fspv-target-env=vulkan1.0","-fvk-stage-io-order=decl","-O3"]
        args+=["-fvk-invert-y" if stage=="vs" else "-fvk-use-dx-position-w"]
        for command in (args+["-Fo",str(dst),str(src)],[val,"--target-env","vulkan1.0",str(dst)]):
            result=subprocess.run(command,capture_output=True,text=True)
            if result.returncode:
                raise ShaderError((result.stderr or result.stdout or f"exit {result.returncode}").strip())
        original_data=dst.read_bytes()
        data,changes=lower_literal_nmax(original_data)
        if changes:
            dst.write_bytes(data)
            result=subprocess.run([val,"--target-env","vulkan1.0",str(dst)],capture_output=True,text=True)
            if result.returncode:
                raise ShaderError("rewrite NMax non valido: "+result.stderr)
    words,bindings=reflect(data,stage,plan)
    return words,{"source_sha256":hashlib.sha256(source.encode()).hexdigest(),
                  "converted_sha256":hashlib.sha256(converted.encode()).hexdigest(),
                  "spirv_sha256":hashlib.sha256(data).hexdigest(),
                  "original_spirv_sha256":hashlib.sha256(original_data).hexdigest(),
                  "rewrites":changes,
                  "pairing":plan,"bindings":bindings,"flags":args[1:]}

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--dxc",required=True)
    parser.add_argument("--spirv-val",required=True)
    parser.add_argument("--vert",type=Path,required=True)
    parser.add_argument("--frag",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--manifest",type=Path,required=True)
    parser.add_argument("--expect-fixture",action="store_true")
    args=parser.parse_args()
    manifest={"tools":{
        "dxc":subprocess.check_output([args.dxc,"--version"],text=True).strip(),
        "spirv-val":subprocess.check_output([args.spirv_val,"--version"],text=True).strip()}}
    chunks=['#include <stdint.h>','#include <stddef.h>']
    for path,stage in ((args.vert,"vs"),(args.frag,"ps")):
        words,info=compile_stage(args.dxc,args.spirv_val,path.read_text(),stage)
        if args.expect_fixture and info["bindings"]!=({"ps":{1:"uniform",2:"combined"},"vs":{}}[stage]):
            raise ShaderError("layout effettiva non corrisponde al gate HLSL")
        manifest[stage]=info
        stem="hlsl_texture_vert" if stage=="vs" else "hlsl_texture_frag"
        lines=[", ".join(f"0x{v:08x}" for v in words[i:i+8])+"," for i in range(0,len(words),8)]
        chunks.append("const uint32_t "+stem+"[] = {\n"+"\n".join(lines)+"\n};")
        chunks.append("const size_t "+stem+"_bytes=sizeof("+stem+");")
    args.output.write_text("\n\n".join(chunks)+"\n")
    args.manifest.write_text(json.dumps(manifest,indent=2,sort_keys=True)+"\n")

if __name__=="__main__":
    main()
