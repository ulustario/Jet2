"""Fixup del caricatore font reale e determinazione esplicita del limite lettura."""
def one(text,old,new,path):
    if text.count(old)!=1:
        raise RuntimeError(f"{path}: anchor font non univoco: {old[:80]!r}")
    return text.replace(old,new,1)

def apply_boot_fixups(rel,data):
    if rel=="JSRF/Files/CPlayDemo.cpp":
        # Il singolo nop originale serve solo al layout del binario x86.
        text=data.decode("latin1").replace("\\r\\n","\\n")
        return one(text,"__asm nop","(void)0; // istruzione senza effetti nell\'originale",rel).encode("latin1")
    if rel!="MUSASHI/MGameGL.cpp":
        return data
    text=data.decode("latin1").replace("\r\n","\n")
    text=one(text,'#include "MGameGL.hpp"','#include "MGameGL.hpp"\n#include "native_boot_font.hpp"',rel)
    text=one(text,"\tmemcpy(dest, data, 96 * sizeof(FontGlyph));",
        "\t// Il file Xbox e' little-endian anche su PPC. Il mode 1 ha come\n"
        "\t// precondizione il buffer intero, il mode 2 lo verifica prima.\n"
        "\tif (!jet2::xbox360::decode_boot_font_metrics(dest,data,jet2::xbox360::boot_font_file_bytes)) return E_FAIL;",rel)
    text=one(text,"\t\t\t\tbuf = GlobalAlloc(0x40, size);\n"
        "\t\t\t\tif (buf != 0) {\n"
        "\t\t\t\t\tReadBytes(hFile, buf, size);\n"
        "\t\t\t\t\thr = this->BuildFont(mem, this->textureIndex, (BYTE *)buf);\n"
        "\t\t\t\t\tGlobalFree(buf);\n"
        "\t\t\t\t} else {\n\t\t\t\t\thr = 0x8007000E;\n\t\t\t\t}",
        "\t\t\t\tconstexpr DWORD required = jet2::xbox360::boot_font_file_bytes;\n"
        "\t\t\t\t// BuildFont usa solo il prefisso documentato: evita overread/allocazioni arbitrarie.\n"
        "\t\t\t\tif (size < required || size == 0xffffffffu) { hr = E_FAIL; }\n"
        "\t\t\t\telse if ((buf = GlobalAlloc(0x40, required)) != 0) {\n"
        "\t\t\t\t\thr = ReadBytes(hFile, buf, required) == required ? this->BuildFont(mem, this->textureIndex, (BYTE *)buf) : E_FAIL;\n"
        "\t\t\t\t\tGlobalFree(buf);\n"
        "\t\t\t\t} else { hr = E_OUTOFMEMORY; }",rel)
    return text.encode("latin1")
