"""Correzioni mirate della logica game in staging PPC32."""
from native32_math import one

def apply_core_fixups(rel, data):
    if rel not in ("JSRF/Core/GameHelpers.cpp","JSRF/Core/KeyframeAnimation.cpp"):
        return data
    text=data.decode("latin-1").replace("\r\n","\n")
    if rel == "JSRF/Core/GameHelpers.cpp":
        # Lo xsdk CRT è il solo proprietario dell'allocatore generale.
        # Non duplicare operator new/delete, né lasciare malloc() nullable al posto
        # della normale semantica C++ di operator new.
        text=one(text,"void * __cdecl operator new(unsigned int size) {\n\treturn malloc(size);\n}","// operator new fornito dal CRT nativo")
        text=one(text,"void __cdecl operator delete(void * ptr) {\n\tfree(ptr);\n}","// operator delete fornito dal CRT nativo")
    else:
        text=one(text,"void * __cdecl operator new(unsigned size);","#include <new>")
    return text.encode("latin-1")
