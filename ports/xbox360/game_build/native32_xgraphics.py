"""Adatta il compressore S3 originale già incluso in Jet2Decomp.

Nessun nuovo codec: conserva CodeRGBBlock/CodeAlphaBlock e la quantizzazione.
Corregge gli accessi LE e i buffer parziali; niente SDK proprietario o asm x86.
"""
import re

def one(text,old,new):
    if text.count(old)!=1: raise RuntimeError(f"S3 anchor cambiato: {old[:80]}")
    return text.replace(old,new,1)

def apply_xgraphics_fixups(path,text):
    name=str(path).replace("\\","/")
    if name.endswith("XDK/XGraphics/s3_quant.cpp"):
        # Evita risultati indeterminati dei candidati alpha vuoti/punti coincidenti.
        text=one(text,"int     endPointOut     [5][2];","int     endPointOut     [5][2] = {};")
        text=one(text,"int     index       [5][MAX_PIXEL_PER_BLOCK];","int     index       [5][MAX_PIXEL_PER_BLOCK] = {};")
        text=one(text,"int diaInd0,diaInd1;","int diaInd0=0,diaInd1=0;")
        # getDiameter normalmente chiamata solo se non tutti uguali.
        # Protezione del caso senza distanza positiva, prima di 1/sqrt.
        marker="dia = 1.0 / sqrt(dia);"
        if marker in text:
            text=one(text,marker,"if(!(dia>0.0)){axis[0]=1.0;axis[1]=axis[2]=0.0;return;}\n    "+marker)
        text=one(text,"STATIC_ARR double endPoint_[2];","[[maybe_unused]] STATIC_ARR double endPoint_[2];")
        a=text.index("static double __stdcall quantizeAlpha") if "static double __stdcall quantizeAlpha" in text else text.index("quantizeAlpha(")
        suffix=text[a:];suffix=one(suffix,"double num_ = 0;","[[maybe_unused]] double num_ = 0;");text=text[:a]+suffix
        return text
    if not name.endswith("XDK/XGraphics/s3_intrf.cpp"):return text
    text=one(text,'#include "segments.h"\n#include <xtl.h>\n#include <xgraphics.h>\n#include <math.h>\n#include <crtdbg.h>',
                  '#include "native_xgraphics_abi.hpp"')
    start=text.index("_inline unsigned getNrOfShifts(")
    end=text.index("\n}",start)+2
    text=text[:start]+r"""static inline unsigned getNrOfShifts(DWORD mask){return mask?unsigned(__builtin_ctz(mask)):0;}
static inline DWORD native_texel(const BYTE* block,DWORD pitch,int x,int y,int bpp){
    const BYTE* p=block+size_t(y)*pitch+size_t(x)*bpp;
    return bpp==4?jet2::xbox360::texel::load32(p):bpp==2?jet2::xbox360::texel::load16(p):p[0];
}"""+text[end:]
    text=one(text,"BOOL bPreMultiply = dwFlags & XGCOMPRESS_PREMULTIPLY;",
        "BOOL bPreMultiply = (dwFlags & 1) != 0; // unica flag osservata: DXT2/4 premoltiplicati")
    text=one(text,"if( !pSrcData || !pDestBuf )",
        "if(!pSrcData||!pDestBuf||!dwWidth||!dwHeight||dwWidth>4096||dwHeight>4096||\n       (dwFlags&~DWORD(1))||!(fAlphaRef>=0.0f&&fAlphaRef<=1.0f))")
    text=one(text,"dwEncodeType = S3TC_ENCODE_RGB_FULL|S3TC_ENCODE_ALPHA_INTERPOLATED;\n        dwBytesPerBlock = 16;\n        break;\n    }",
        "dwEncodeType = S3TC_ENCODE_RGB_FULL|S3TC_ENCODE_ALPHA_INTERPOLATED;\n        dwBytesPerBlock = 16;\n        break;\n    default: return E_INVALIDARG;\n    }")
    # Flags oltre 0/1 non usate dal gioco, rifiutate invece di inventare valori SDK.
    text=one(text,'''    if( dwFlags & XGCOMPRESS_NEEDALPHA0 )
        dwEncodeType |= S3TC_ENCODE_ALPHA_NEED0;
    if( dwFlags & XGCOMPRESS_NEEDALPHA1 )
        dwEncodeType |= S3TC_ENCODE_ALPHA_NEED1;
    if( dwFlags & XGCOMPRESS_PROTECTNONZERO )
        dwEncodeType |= S3TC_ENCODE_ALPHA_PROTECTNONZERO;
''','')
    text=one(text,"dwWidthInBytes = ( dwWidth >> 2 ) * dwBytesPerBlock;","dwWidthInBytes = ((dwWidth+3)/4)*dwBytesPerBlock;")
    text=one(text,"if( dwDestPitch < dwWidthInBytes )",
        "if(dwDestPitch<dwWidthInBytes||dwSrcPitch<dwWidth*fi.bpp||\n       uint64_t(dwHeight-1)*dwSrcPitch+dwWidth*fi.bpp>SIZE_MAX||\n       uint64_t((dwHeight+3)/4-1)*dwDestPitch+dwWidthInBytes>SIZE_MAX)")
    text=one(text,"DWORD *  rgbBitMask;","DWORD rgbBitMask[3];")
    text=one(text,"rgbBitMask = &fi.dwRMask;","rgbBitMask[0]=fi.dwRMask;rgbBitMask[1]=fi.dwGMask;rgbBitMask[2]=fi.dwBMask;")
    text=one(text,"unsigned aRef;","unsigned aRef=0;")
    # Nessun puntatore oltre la fine del buffer anche per mip 1x1/2x2.
    text=one(text,"    DWORD DestPitchIncrement;   // Number of BYTEs to increment dest ptr, per row\n","")
    text=one(text,"    DestPitchIncrement = dwDestPitch - dwWidthInBytes;\n","")
    text=one(text,"for ( y = 0; y < (int)dwHeight; y += 4, lpSrcBuf += dwSrcPitch * 4 )",
                  "for ( y = 0; y < (int)dwHeight; y += 4 )")
    text=one(text,"blockHeight=min(dwHeight-y,4);\n        lpSrcCur=lpSrcBuf;",
                  "blockHeight=(int)dwHeight-y<4?(int)dwHeight-y:4;\n        lpSrcCur=lpSrcBuf+size_t(y)*dwSrcPitch;\n        lpDstBuf=(BYTE*)pDestBuf+size_t(y/4)*dwDestPitch;")
    text=one(text,"for ( x = 0; x <( int)dwWidth; x += 4, lpSrcCur += bpp * 4 )",
                  "for ( x = 0; x <( int)dwWidth; x += 4 )")
    text=one(text,"blockWidth=min(dwWidth-x,4);\n            b.n=0;",
                  "blockWidth=(int)dwWidth-x<4?(int)dwWidth-x:4;\n            lpSrcCur=lpSrcBuf+size_t(y)*dwSrcPitch+size_t(x)*bpp;\n            b.n=0;")
    text=one(text,"        lpDstBuf += DestPitchIncrement;\n","")
    # Le quattro letture numeriche attive hanno lo stesso schema; non accedere
    # a texel fuori dal blocco parziale. Le sezioni #if 0 storiche restano morte.
    pattern=r"DWORD dwCurTexel;\s*switch\( bpp \)\s*\{\s*case 4:dwCurTexel = \*\(DWORD \*\)lpCur;\s*break;\s*case 2:dwCurTexel = \(DWORD\)\(\*\(WORD \*\)lpCur\);\s*break;\s*case 1:dwCurTexel = \(DWORD\)\(\*\(BYTE \*\)lpCur\);\s*break;\s*\}"
    text,count=re.subn(pattern,"DWORD dwCurTexel = (ix<blockWidth&&iy<blockHeight)?native_texel(lpSrcCur,dwSrcPitch,ix,iy,bpp):0;",text)
    if count!=4:raise RuntimeError(f"S3 pixel read anchors {count}")
    text=re.sub(r",\s*lpCur\s*\+=\s*dwSrcPitch\s*-\s*4\s*\*\s*bpp","",text)
    text=re.sub(r",\s*lpCur\s*\+=\s*bpp","",text)
    text=re.sub(r"^\s*unsigned char \*lpCur;[^\n]*\n","\n",text,flags=re.M)
    text=re.sub(r"^\s*lpCur=lpSrcCur;\s*$","",text,flags=re.M)
    text=one(text,"unsigned short(floor(( ( dwCurTexel & fi.dwAMask ) >> aShift ) / float( fi.dwAMask >> aShift )* 15.0f + 0.5f ))",
                  "static_cast<unsigned short>(floor(( ( dwCurTexel & fi.dwAMask ) >> aShift ) / float( fi.dwAMask >> aShift )* 15.0f + 0.5f ))")
    # BC1/2/3 blocchi LE, indice alpha è esattamente tre byte.
    text=one(text,"*(unsigned short *)lpDstBuf=val;","jet2::xbox360::texel::store16(lpDstBuf,val);")
    text=one(text,"*(unsigned short *)lpDstBuf=0;","jet2::xbox360::texel::store16(lpDstBuf,0);")
    text=one(text,"*(unsigned *)(lpDstBuf)|=val;","jet2::xbox360::texel::store24(lpDstBuf,val);")
    text=one(text,"*(unsigned short *)lpDstBuf=endPt[k];","jet2::xbox360::texel::store16(lpDstBuf,endPt[k]);")
    text=one(text,"*(unsigned *)lpDstBuf=dwIndex;","jet2::xbox360::texel::store32(lpDstBuf,dwIndex);")
    # Endpoints uguali white: ++0xffff produce wrap 0 e indice errato.
    # Mantieni il colore esatto usando il secondo endpoint quando necessario.
    text=one(text,"                endPt[1]++;\n                for (k=0;k<b.n;k++) {\n                    b.index[k]=0;\n                }",
        '''                if(endPt[1]<0xffff){
                    endPt[1]++;
                    for(k=0;k<b.n;k++)b.index[k]=0;
                }else{
                    endPt[0]--;
                    for(k=0;k<b.n;k++)b.index[k]=1;
                }''')
    return text
