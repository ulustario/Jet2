"""PPC32: conserva le superfici Xbox in byte LE canonici, anche durante Lock.

Modifica soltanto i punti che interpretano numericamente una texel; le
copie BGRA, BC o payload save continuano ad essere semplici copie di byte.
"""
import re

def one(text,old,new):
    if text.count(old)!=1: raise RuntimeError(f"anchor dinamico cambiato: {old[:80]}")
    return text.replace(old,new,1)

def apply_dynamic_texel_fixups(path,text,functions=None):
    path=str(path).replace("\\","/")
    if path.endswith("MUSASHI/MGameGL.cpp"):
        # FillBits è l'unico writer numerico di colore in CSurface. Il formato
        # effettivo è derivato dalla tabella originale, non dal pitch padding.
        marker='#include "CSurface.hpp"'
        text=one(text,marker,marker+'\n#include "native_texel_le.hpp"\nextern void HostTextureTouched(size_t);\nextern DWORD g_memoryFormats[16];\nextern void HostFatal(const char*,...);\nextern void HostLog(const char*,...);')
        name="void CSurface::FillBits(void * dest, int pitch, DWORD value) {"
        start=text.index(name)
        end=text.index("\n}",start)+2
        text=text[:start]+name+r"""
    // Le superfici conservano i byte Xbox LE anche quando il CPU è big-endian.
    // 0..15 sono gli indici originali: Formati RGB 16/32 bit e luminanza8.
    const DWORD actual=this->format<16?g_memoryFormats[this->format]:0xffffffff;
    const unsigned bpp=jet2::xbox360::texel::pixel_bytes(actual);
    if(this->width&&this->height&&!jet2::xbox360::texel::fill_le(dest,this->width,this->height,pitch,bpp,value))
        HostFatal("Xenos invalid surface fill format %x",(unsigned)actual);
}"""+text[end:]
        # L'upload GPU può essere avvenuto durante una lock. Invalidare dopo
        # le scritture, compresa la copia swizzled; non scambiare BGRA.
        text=one(text,"void __stdcall CImageSurface::Unlock() {\n}",
            "void __stdcall CImageSurface::Unlock() {\n    if(this->surface)HostTextureTouched((size_t)this->surface->Data);\n}")
        marker="void __stdcall CTextureSurface::Unlock() {"
        start=text.index(marker);end=text.index("\n}",start)
        text=text[:end]+"\n    if(this->texture)HostTextureTouched((size_t)this->texture->Data);"+text[end:]
        # Il copy lineare di una texture swizzled è memoria VirtualAlloc del
        # CTextureSurface, non una risorsa D3D. Usa la dimensione/forma reali.
        start=text.index("HRESULT CTextureSurface::ViewTexture(")
        end=text.index("\n}",start)+2
        fn=text[start:end]
        a=fn.index("\t\tswitch (desc.Format) {")
        b=fn.index("\n\t\t}",a)+4
        fn=fn[:a]+r"""        this->bpp=jet2::xbox360::texel::pixel_bytes(desc.Format);
        if(!this->bpp)return 0x80004002;
        if(!desc.Width||!desc.Height||desc.Width>4096||desc.Height>4096||
           desc.Width>UINT32_MAX/this->bpp/desc.Height)return 0x80070057;
"""+fn[b:]
        text=text[:start]+fn+text[end:]
        start=text.index("HRESULT __stdcall CTextureSurface::Lock(")
        end=text.index("\n}",start)+2
        fn=text[start:end].replace("SwizzleCursor state(this->width, this->width, 1);",
                                    "SwizzleCursor state(this->width, this->height, 1);")
        a=fn.index("\t\tif (this->bpp == 4) {")
        b=fn.index("\n\t\t}",fn.index("\t\t} else {",a))+4
        fn=fn[:a]+r"""        if(UnswizzleTexels(&state,copy,(BYTE*)locked.pBits,int(this->bpp*8))<0)
            return 0x80070057;
"""+fn[b:]
        text=text[:start]+fn+text[end:]
        start=text.index("void __stdcall CTextureSurface::Unlock() {")
        end=text.index("\n}",start)+2
        fn=text[start:end].replace("if (copy != NULL) {","if (copy != NULL && this->lockedBits != NULL) {")
        fn=fn.replace("SwizzleCursor state(this->width, this->width, 1);",
                      "SwizzleCursor state(this->width, this->height, 1);")
        a=fn.index("\t\tif (this->bpp == 4) {")
        b=fn.index("\n\t\t}",fn.index("\t\t} else {",a))+4
        fn=fn[:a]+r"""        if(SwizzleTexels2D(&state,(BYTE*)this->lockedBits,copy,int(this->bpp*8))<0)
            HostFatal("Xenos texture swizzle failed");
        this->lockedBits=NULL;
"""+fn[b:]
        text=text[:start]+fn+text[end:]
        marker="ULONG __stdcall CTextureSurface::Release() {\n\tif (--this->refCount == 0) {"
        text=one(text,marker,marker+r"""
        if(this->surface){
            if(!VirtualFree(this->surface,0,MEM_RELEASE))HostLog("Xenos texture copy free failed");
            this->surface=NULL;
        }""")
        return text
    if path.endswith("MUSASHI/GraphicsInitialize.cpp"):
        marker="void __stdcall CMGameGL::WaitForVBlank(UINT mode) {"
        return one(text,marker,marker+r"""
    // mode 0 attende l'ingresso in VBlank: usare la vera wait del device.
    // Le altre modalità mantengono il comportamento originale (DISPLAY
    // segnala esplicitamente scanline non disponibile, OFFSCREEN timer test).
    if(mode==0){ D3DDevice_BlockUntilVerticalBlank(); return; }""")
    if path.endswith("JSRF/Graffiti/GraffitiTagSave.cpp"):
        text='#include "native_texel_le.hpp"\n'+text
        # g_savedPicture resta raw LE (SaveTag e WriteTagSave lo serializzano).
        # Solo CompressPicture valuta RGB565 numericamente.
        return one(text,"UINT c = g_savedPicture[i];",
            "UINT c = jet2::xbox360::texel::load16(g_savedPicture+i);")
    if path.endswith("JSRF/Graffiti/GraffitiMenuPictures.cpp"):
        text='#include "native_texel_le.hpp"\n'+text
        # Il file TGA ha offset 0x12: DWORD* potenzialmente disallineato.
        text=one(text,"DWORD * src = (DWORD *)((BYTE *)*file + 0x12);",
            "const BYTE * src = (const BYTE *)*file + 0x12;")
        return one(text,"dst[(int)(fy + fx)] = src[g_filePictureSizes[index].w * row + x];",
            "jet2::xbox360::texel::copy32(dst+(int)(fy+fx),src+4*(g_filePictureSizes[index].w*row+x));")
    return text
