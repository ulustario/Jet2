"""Correzioni CPU vertex layout specifiche dello staging PPC32."""
from typing import Callable

def one(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"modello mesh cambiato: {old!r}")
    return text.replace(old, new, 1)

def apply_mesh_fixups(src, functions: Callable):
    # I tre check di layout originali fanno cadere intenzionalmente
    # position kind 8 nel caso 2/6 quando è presente il flag packed bones.
    fall="\t\tif (!(flags & 0x1000)) {\n\t\t\tbreak;\n\t\t}\n\tcase 2:"
    if src.count(fall)!=3: raise RuntimeError("attesi tre fallthrough FVF")
    src=src.replace(fall,fall.replace("\n\tcase 2:","\n        [[fallthrough]];\n\tcase 2:"))
    funcs = {name:(a,b) for name,a,b in functions(src)}
    # La dimensione usa le stesse regole originali di VertexFormat e
    # TexCoordSize; i dati in ingresso sono già DWORD nativi.
    helper = """static size_t Native32MeshWords(DWORD flags) {
    unsigned kind = flags & 0xE;
    unsigned sets = (flags & 0xF00) >> 8;
    if ((kind != 2 && kind != 6 && (kind != 8 || !(flags & 0x1000))) || sets > 4)
        return 0;
    size_t words = kind == 2 ? 3 : kind == 6 ? 4 : 5;
    if (flags & 0x10) words += 3;
    if (flags & 0x40) ++words;
    if (flags & 0x80) ++words;
    for (unsigned set=0; set<sets; ++set) words += TexCoordSize(flags,set);
    return words;
}
static bool Native32MeshSpan(const MeshDescription *mesh, const void *dst, DWORD destFlags) {
    if (!mesh) return false;
    size_t srcWords = Native32MeshWords(mesh->flags), dstWords = Native32MeshWords(destFlags);
    if (!srcWords || !dstWords) return false;
    if (!mesh->vertexCount) return true;
    if (!mesh->vertices || !dst || ((uintptr_t)mesh->vertices & 3) || ((uintptr_t)dst & 3))
        return false;
    if ((mesh->stride & 3) || mesh->stride < srcWords * 4)
        return false;
    if (mesh->vertexCount > SIZE_MAX / mesh->stride || mesh->vertexCount > SIZE_MAX / (dstWords * 4))
        return false;
    // Le effettive dimensioni dei buffer sono già verificate dal loader/
    // allocatore. Qui si verifica la rappresentazione e la matematica span.
    if (mesh->vertexCount * (size_t)mesh->stride > UINTPTR_MAX - (uintptr_t)mesh->vertices ||
        mesh->vertexCount * dstWords * 4 > UINTPTR_MAX - (uintptr_t)dst)
        return false;
    return true;
}
static DWORD *Native32MissingTexCoords(DWORD *dest, DWORD flags, unsigned sets) {
    for (unsigned set=0; set<sets; ++set)
        for (int i=0; i<TexCoordSize(flags,set); ++i) *dest++=0;
    return dest;
}
"""
    a,b=funcs["ConvertMeshVertices"]
    convert=src[a:b]
    convert=one(convert,"\n\tif (CheckLayout(destFlags) >= 0) {",
      "\n    if (!Native32MeshSpan(mesh,destBuffer,destFlags)) return 0x80070057;\n\tif (CheckLayout(destFlags) >= 0) {")
    convert=one(convert,"\t\t\t\tconst DWORD * vertex = source;",
      "\t\t\t\tsource = (const DWORD *)(mesh->vertices + (size_t)i * mesh->stride);\n\t\t\t\tconst DWORD * vertex = source;")
    # Dopo source++ (diffuse) l'indice speculare è source[0], non [1].
    convert=one(convert,"colors[1] = source[1];","colors[1] = source[0];")
    # Il codice originale hardcode 2 componenti per set mancanti e
    # persino avanza sei parole dopo averne scritte otto per 4 set.
    import re
    pattern=r"if \(srcSets == 0\) \{\n((?:\s*dest\[\d+\] = dest\[\d+\] = 0;\n)+)\s*dest \+= \d+;[^\n]*\n(\s*)\}"
    count=[0]
    def fill(m):
        count[0]+=1
        return "if (srcSets == 0) {\n"+m.group(2)+"    dest = Native32MissingTexCoords(dest,destFlags,"+str(count[0])+");\n"+m.group(2)+"}"
    convert=re.sub(pattern,fill,convert)
    if count[0]!=4: raise RuntimeError("attesi quattro rami senza texture, trovati "+str(count[0]))
    src=src[:a]+convert+src[b:]
    a,b=funcs["WriteOutlineVertices"]
    outline=src[a:b]
    outline=one(outline,"\n\tUINT i;",
      "\n    if (!Native32MeshSpan(mesh,destBuffer,destFlags) || !(mesh->flags & 0x10) ||\n"
      "        (destFlags & 0x40) == 0 || (destFlags & ~0x104E) != 0) return 0x80070057;\n\tUINT i;")
    outline=one(outline,"\tfor (i = 0; i < mesh->vertexCount; i++) {",
      "\tfor (i = 0; i < mesh->vertexCount; i++) {\n"
      "\t\tsource = (const float *)(mesh->vertices + (size_t)i * mesh->stride);")
    src=src[:a]+helper+"\n"+outline+src[b:]
    # Il backup CPU rimane numerico nativo. Serializziamo solo le lane
    # PBYTE4 dopo la copia/conversione nel buffer grafico, prima di Unlock.
    funcs = {name:(a,b) for name,a,b in functions(src)}
    for name,layout in (("CBufferEntryList::MakeEntryFromMesh","layout"),
                        ("CBufferEntryList::MakeOutlineEntry","format")):
        a,b=funcs[name]
        body=src[a:b]
        line=next(line for line in body.splitlines() if "buffer->UnlockVertices();" in line)
        indent=line[:len(line)-len(line.lstrip())]
        body=one(body,line,
            indent+"if (res >= 0 && mesh->vertices != NULL && !jet2::xbox360::serialize_model_bone_indices(\n"
            +indent+"        data, mesh->vertexCount, buffer->GetBufferProperty(2), "+layout+")) res = 0x80070057;\n"+line)
        if name.endswith("MakeEntryFromMesh"):
            body=one(body,"if (flags & 0x200) {","if (res >= 0 && (flags & 0x200)) {")
        src=src[:a]+body+src[b:]
        funcs = {name:(a,b) for name,a,b in functions(src)}
    return '#include "native_model_bone_upload.hpp"\n'+src
