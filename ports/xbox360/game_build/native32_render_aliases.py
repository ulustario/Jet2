"""Alias renderer originali (ICF Xbox) con corpi identici e ABI nativa."""
import re

def generate_render_aliases(repo, functions):
    base=repo/"Jet2Decomp/src"
    aliases=dict(re.findall(r"^ALIAS <([^>]+)> = <([^>]+)>", 
                           (base/"JSRF/aliases.asm").read_text(encoding="latin-1"),re.M))
    specs=[]
    for part in (2,4,5,6,7,8):
        specs.append((f"?InitDrawPart{part}@@YGJPAUCDrawFactory@@@Z",
                      "?BeginScene@CMGameGL@@UAGJXZ",
                      f"HRESULT __stdcall InitDrawPart{part}(CDrawFactory*)",
                      "MUSASHI/MGameGL.cpp","CMGameGL::BeginScene","return 0;"))
        specs.append((f"?ReleaseDrawPart{part}@@YGXPAUCDrawFactory@@@Z",
                      "?DrawListDefault@CActBase@@UAEXI@Z",
                      f"void __stdcall ReleaseDrawPart{part}(CDrawFactory*)",
                      "JSRF/Event/Action.cpp","CActBase::DrawListDefault",""))
    specs.append(("?ClearDefaultViewport@CMGameGL@@QAEXXZ","?Exec0Default@CActBase@@UAEXXZ",
                  "void CMGameGL::ClearDefaultViewport()","JSRF/Event/Action.cpp","CActBase::Exec0Default",""))
    specs.append(("?DrawDebugExtras@@YAXXZ","?Exec0Default@CActBase@@UAEXXZ",
                  "void DrawDebugExtras()","JSRF/Event/Action.cpp","CActBase::Exec0Default",""))
    out=['// Generato da aliases.asm: funzioni di leaf folding originali.',
         '#include "DrawObjects.hpp"']
    for alias,target,signature,path,name,expected in specs:
        if aliases.get(alias)!=target:
            raise RuntimeError(f"alias originale cambiato: {alias}")
        src=(base/path).read_text(encoding="latin-1")
        bodies=[src[a:b] for n,a,b in functions(src) if n==name]
        if len(bodies)!=1:
            raise RuntimeError(f"funzione alias mancante/ambigua: {name}")
        # Non fare reinterpret_cast di this tra classi diverse; il linker
        # originale ha unito identici leaf senza accesso a this. Copiare
        # solo quel corpo, verificando che continui senza effetti.
        body=bodies[0][bodies[0].index("{")+1:-1].strip()
        if body!=expected:
            raise RuntimeError(f"alias non più leaf: {name}")
        out.append(f"// {alias} -> {target} ({path})")
        out.append(signature+" { "+body+" }")
    return ("\n".join(out)+"\n").encode("latin-1")
