"""Correzioni mirate della logica game in staging PPC32."""
from native32_math import one

def apply_core_fixups(rel, data):
    if rel not in ("JSRF/Core/GameHelpers.cpp","JSRF/Core/KeyframeAnimation.cpp","JSRF/Jet2.cpp","JSRF/Musashi.cpp","JSRF/Files/FileManager.cpp"):
        return data
    text=data.decode("latin-1").replace("\r\n","\n")
    if rel == "JSRF/Core/GameHelpers.cpp":
        # Lo xsdk CRT è il solo proprietario dell'allocatore generale.
        # Non duplicare operator new/delete, né lasciare malloc() nullable al posto
        # della normale semantica C++ di operator new.
        text=one(text,"void * __cdecl operator new(unsigned int size) {\n\treturn malloc(size);\n}","// operator new fornito dal CRT nativo")
        text=one(text,"void __cdecl operator delete(void * ptr) {\n\tfree(ptr);\n}","// operator delete fornito dal CRT nativo")
    elif rel == "JSRF/Core/KeyframeAnimation.cpp":
        text=one(text,"void * __cdecl operator new(unsigned size);","#include <new>")
    elif rel == "JSRF/Jet2.cpp":
        text=one(text,"void main(void) {","int main(void) {")
        text=one(text,"\tg_lpActMan->RunMainLoop();\n\tdelete g_lpActMan;","\tint result = g_lpActMan->RunMainLoop();\n\tdelete g_lpActMan;\n\tg_lpActMan = NULL;\n\treturn result;")
    elif rel == "JSRF/Files/FileManager.cpp":
        # Stesso percorso failure dell\u0027originale, senza salto illegale GCC attraverso lo scope case 7.
        text=one(text,"\t\t\t\tgoto fail;","\t\t\t\tthis->AbandonRead();\n\t\t\t\tthis->tagImage.done = TRUE;\n\t\t\t\tthis->tagFallbackUsed = TRUE;\n\t\t\t\treturn TRUE;")
        text=one(text,"\t\t\t\tfail:\n","")
    else:
        # Il parametro istanza dell'XDK ha 32 bit. Mai troncare un puntatore LP64.
        text=one(text,"\tint ret = CreateInputManager((UINT)this->instance, this->window, 0, &g_inputManager, NULL);",
                 "\tconst std::uintptr_t instanceValue = reinterpret_cast<std::uintptr_t>(this->instance);\n\tif (instanceValue > UINT32_MAX) return E_INVALIDARG;\n\tint ret = CreateInputManager(static_cast<UINT>(instanceValue), this->window, 0, &g_inputManager, NULL);")
    return text.encode("latin-1")
