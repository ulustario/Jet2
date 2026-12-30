"""Fixups ABI nativi dei soli oggetti audio MUSASHI.
Le classi C++ sono allocate/lette per tipo; i vecchi controlli di offset
privati VC7 non sono un ABI file/hardware su GCC. Conserviamo le verifiche
delle strutture che attraversano le API gioco/DirectSound.
"""
import re

def one(text,old,new):
    if text.count(old)!=1:
        raise RuntimeError("Audio native32: source cambiata: "+repr(old))
    return text.replace(old,new,1)

def apply_audio_fixups(rel,data):
    if rel not in (
        "MUSASHI/CSoundBuffer.hpp","MUSASHI/CStreamSound.hpp",
        "MUSASHI/CSoundBuffer.cpp","MUSASHI/CStreamSound.cpp",
        "MUSASHI/RiffReader.cpp","MUSASHI/CGamepad.hpp",
        "JSRF/Sound/SoundBankPlay.cpp","JSRF/Sound/CStageSoundQueue.cpp",
        "JSRF/Sound/CTrtADXStreamManagerXbox.cpp","JSRF/Sound/PlayerSounds.cpp"):
        return data
    text=data.decode("latin1").replace("\r\n","\n")
    if rel=="MUSASHI/CGamepad.hpp":
        text=one(text,'#include "ClassFactory.hpp"','#include "ClassFactory.hpp"\n#include "legacy_xinput.hpp"')
    elif rel=="JSRF/Sound/SoundBankPlay.cpp":
        # VC7 manteneva la variabile dichiarata nel primo for anche oltre il
        # suo scope. GCC richiede la seconda dichiarazione.
        text=one(text,"for (copy = 0; copy < wav->copies; copy++)",
                 "for (UINT copy = 0; copy < wav->copies; copy++)")
    elif rel=="JSRF/Sound/CStageSoundQueue.cpp":
        # BankSound::id e' int e index UINT: conserva esattamente i bit sentinel.
        text=one(text,"{ 0xffffffff, 0xffffffff }","{ -1, 0xffffffff }")
    elif rel=="JSRF/Sound/CTrtADXStreamManagerXbox.cpp":
        # Non importare intrin.h XSDK (macro Interlocked incompatibili con
        # XTL del gioco). Il solo uso era il seed dello shuffle. Il clock
        # nativo e' fornito dal servizio QueryPerformanceCounter reale.
        # prepare_game visita anche l'originale prima di applicare overlay.
        # L'originale non possiede affatto il generatore shuffle del port;
        # nessuna correzione in quel caso, ma rifiuta una variante parziale.
        if ("#include <intrin.h>" not in text and "__rdtsc()" not in text
                and "ShuffleRandom(" not in text):
            return data
        text=one(text,"#include <intrin.h>\n","")
        text=one(text,"if (!state) state = __rdtsc() | 1;",
                 """if (!state) {
        LARGE_INTEGER tick = {};
        QueryPerformanceCounter(&tick);
        state = (unsigned __int64)tick.QuadPart | 1;
    }""")
    elif rel=="JSRF/Sound/PlayerSounds.cpp":
        # Originale usa due void* per piccoli ID banco restituiti da FileGet
        # (CURRENT_PLAYER y=9/10), non puntatori da dereferenziare.
        # L'overlay desktop li usa come UINT dopo il widening x64.
        if "static void PlayArmEnd(" not in text:
            return data # originale contiene gia' i cast VC7
        text=one(text,'#include "../Player/PlayerTick.hpp"','#include "../Player/PlayerTick.hpp"\n#include <cstdint>\n\nstatic UINT SfxBankToken(const void* token) noexcept {\n    return static_cast<UINT>(reinterpret_cast<std::uintptr_t>(token));\n}')
        text,n=re.subn(r"this->(?:player|common)SfxFileID",lambda m:"SfxBankToken("+m.group(0)+")",text)
        if n!=50:
            raise RuntimeError(f"Audio native32: source sound bank calls changed: {n} vs 50")
        # Target offline: la notifica NetGhost aggiunta nel port PC non
        # appartiene al gioco originale. Conserva FollowSound/playSound.
        text=one(text,"void NetGhostSound(const CPlayer * player, UINT sound);   // Player/NetGhost.cpp\n","")
        text=one(text,"\tNetGhostSound(player, bank == player->playerSfxFileID ? 0x80 | cue : cue);\n","")
    elif rel=="MUSASHI/RiffReader.cpp":
        # VC7 permetteva iteratori default e _Mynode. GCC usa il sentinella
        # end() della stessa lista, preservando la ricerca e lo splice.
        text=one(text,"ChunkIt nodeA;\n\t\t\t\tChunkIt nodeB;",
                 "ChunkIt nodeA = this->children.end();\n\t\t\t\tChunkIt nodeB = this->children.end();")
        text=one(text,"nodeA._Mynode() != NULL && nodeB._Mynode() != NULL",
                 "nodeA != this->children.end() && nodeB != this->children.end()")
    elif rel=="MUSASHI/CSoundBuffer.hpp":
        # Stesse correzioni di risultato già usate nel port Jet2 x64.
        text=one(text,"GetVolumeFractionInline(int * out) {\n\t\tHRESULT hr;",
                 "GetVolumeFractionInline(int * out) {\n\t\tHRESULT hr = S_OK;")
        old=re.search(r"#define MEMBER_OFFSET\(type, member\).*?typedef char check_Effect\[[^\n]*\];",text,re.S)
        if not old or len(re.findall(r"^typedef char check_",old.group(0),re.M))!=11:
            raise RuntimeError("Audio native32: CSoundBuffer layout checks cambiati")
        # Layout dopo vector/list è quello del compilatore; non forzare
        # padding o reinterpretazioni di strutture STL originali VC7.
        checks="""// Layout API PPC32. Nessun offset privato C++/STL del vecchio VC7.
#define MEMBER_OFFSET(type, member) __builtin_offsetof(type, member)
#if __SIZEOF_POINTER__ == 4
static_assert(sizeof(SoundParameters) == 0x48, "SoundParameters PPC32");
static_assert(sizeof(SoundDesc) == 0x23C, "SoundDesc PPC32");
static_assert(sizeof(SoundBlock) == 0x254, "SoundBlock PPC32");
static_assert(sizeof(EffectBlock) == 0x354, "DSP EffectBlock PPC32");
static_assert(sizeof(Listener3DBlock) == 0x40 && sizeof(Buffer3DBlock) == 0x4C, "3D block ABI");
static_assert(sizeof(DSBUFFERDESC) == 0x18 && sizeof(WAVEFORMATEX) == 18, "DSound ABI");
static_assert(sizeof(NotifyDescription) == 0x18, "Notify ABI");
#endif"""
        text=text[:old.start()]+checks+text[old.end():]
    elif rel=="MUSASHI/CStreamSound.hpp":
        # Entrambe le TU CStreamSound.cpp e StreamSoundControl.cpp usano
        # il vero clock monotono a millisecondi di host/posix/kernel.cpp.
        text=one(text,'#include "CSoundBuffer.hpp"\n','#include "CSoundBuffer.hpp"\nextern "C" DWORD GetTickCount();\n')
        old=re.search(r"^typedef char check2_0x30\[.*?^typedef char check2_Desc\[[^\n]*\];",text,re.M|re.S)
        if not old or len(re.findall(r"^typedef char check2_",old.group(0),re.M))!=8:
            raise RuntimeError("Audio native32: CStreamSound layout checks cambiati")
        checks="""// Il campo effectHeader e le coppie mixbin delimitano il blocco DSP.
#if __SIZEOF_POINTER__ == 4
static_assert(sizeof(SoundDesc) == 0x23C && sizeof(LockRegion) == 0x18, "Stream payload ABI");
static_assert(MEMBER_OFFSET(CStreamSound, mixBinPairs) -
              MEMBER_OFFSET(CStreamSound, effectHeader) == sizeof(EffectBlock),
              "CStreamSound contiguous DSP block");
#endif"""
        text=text[:old.start()]+checks+text[old.end():]
    else:
        text=one(text,"\tHRESULT hr;\n\tif (this->directSoundBuffer != NULL) {\n\t\tif (out != NULL) {\n\t\t\t*out = this->frequency;",
                 "\tHRESULT hr = S_OK;\n\tif (this->directSoundBuffer != NULL) {\n\t\tif (out != NULL) {\n\t\t\t*out = this->frequency;")
        text=one(text,"\tHRESULT hr;\n\tif (this->directSoundBuffer != NULL) {\n\t\tint fraction;\n\t\tint level = this->volume;",
                 "\tHRESULT hr = S_OK;\n\tif (this->directSoundBuffer != NULL) {\n\t\tint fraction;\n\t\tint level = this->volume;")
        if rel=="MUSASHI/CStreamSound.cpp":
            text=one(text,"\tHRESULT hr;\n\tif (this->stream != NULL) {\n\t\tif (position != NULL) {\n\t\t\tUINT index = 0;",
                     "\tHRESULT hr = S_OK;\n\tif (this->stream != NULL) {\n\t\tif (position != NULL) {\n\t\t\tUINT index = 0;")
    return text.encode("latin1")
