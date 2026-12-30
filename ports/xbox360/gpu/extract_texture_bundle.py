#!/usr/bin/env python3
"""Estrae dal layer fissato i due shader sintetici e le rispettive entry offline."""
import re
import sys
from pathlib import Path
src=Path(sys.argv[1]).read_text()
chunks=['#include "vulkan4xenon.h"']
entries=[]
for stage,spirv_size,container_size,expected in (
    ("vert",888,220,0x44C70BCFE37A5B64),
    ("frag",556,208,0xF6F8C61514FAA97C),
):
    stem=f"texture_{stage}"
    for suffix,size in (("spirv",spirv_size),("container",container_size)):
        name=f"{stem}_{suffix}"
        match=re.search(r"(?:static )?const uint32_t "+name+r"\[\] = \{[^}]*\};",src)
        if not match:
            raise SystemExit(f"Shader non trovato: {name}")
        words=[int(s,16) for s in re.findall(r"0x[0-9A-Fa-f]+",match[0])]
        if len(words)*4!=size:
            raise SystemExit(f"Dimensione errata di {name}")
        if suffix=="spirv":
            h=0xcbf29ce484222325
            for w in words:
                for n in range(0,32,8):
                    h=((h^((w>>n)&255))*0x100000001b3)&0xffffffffffffffff
            if h!=expected or words[:2]!=[0x07230203,0x00010000]:
                raise SystemExit(f"Hash/versione SPIR-V non corrispondente: {name}")
        chunks.append(match[0])
    resources="NULL, 0"
    if stage=="frag":
        resources="texture_frag_resources, 1"
        source='static const V4xShaderResource texture_frag_resources[] = {\n\t{ V4X_RESOURCE_SAMPLER, 0, 0, 0, 1, 0, 0 },\n};'
        if source not in src:
            raise SystemExit("Risorsa sampler non corrispondente")
        chunks.append(source)
    entry=f"{{ 0x{expected:016X}ull, {spirv_size}, {stem}_container, {container_size}, NULL, 0, {resources}, NULL, 0, false }},"
    if entry not in src:
        raise SystemExit(f"Entry bundle non corrispondente: {stem}")
    entries.append(entry)
chunks.append("static const V4xShader shaders[] = {\n"+ "\n".join(entries)+"\n};")
chunks.append("const V4xShaderBundle v4x_shader_bundle = { shaders, 2 };")
output="\n\n".join(chunks)+"\n"
if len(sys.argv)>2:
    Path(sys.argv[2]).write_text(output)
else:
    print(output,end="")
