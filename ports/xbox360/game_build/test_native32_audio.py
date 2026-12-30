#!/usr/bin/env python3
"""Verifica sostituzioni note sul submodule, senza compilare gioco o asset."""
from pathlib import Path
from native32_audio import apply_audio_fixups

root=Path(__file__).resolve().parents[3]/"Jet2Decomp/src/MUSASHI"
for name,n in (("CSoundBuffer.hpp",1),("CStreamSound.hpp",0),
               ("CSoundBuffer.cpp",2),("CStreamSound.cpp",3)):
    p=root/name
    raw=p.read_bytes()
    result=apply_audio_fixups("MUSASHI/"+name,raw).decode("latin1")
    assert result!=raw.decode("latin1"),name
    assert "typedef char check_0x" not in result and "typedef char check2_0x" not in result
    assert result.count("HRESULT hr = S_OK;")>=n
    if name=="CSoundBuffer.hpp":
        assert "sizeof(SoundDesc) == 0x23C" in result
        assert "sizeof(EffectBlock) == 0x354" in result
    if name=="CStreamSound.hpp":
        assert "CStreamSound contiguous DSP block" in result
assert apply_audio_fixups("MUSASHI/MMath.cpp", b"unrelated")==b"unrelated"
repo=Path(__file__).resolve().parents[3]
for rel,origin,expected,rejected in (
    ("JSRF/Sound/SoundBankPlay.cpp","src","for (UINT copy = 0;","for (copy = 0;"),
    ("JSRF/Sound/CStageSoundQueue.cpp","Jet2Decomp/src","{ -1, 0xffffffff }","{ 0xffffffff, 0xffffffff }"),
    ("JSRF/Sound/CTrtADXStreamManagerXbox.cpp","src","QueryPerformanceCounter(&tick)","__rdtsc()")):
    result=apply_audio_fixups(rel,(repo/origin/rel).read_bytes()).decode("latin1")
    assert expected in result and rejected not in result,rel
    if rel.endswith("CTrtADXStreamManagerXbox.cpp"):
        assert "#include <intrin.h>" not in result
# prepare_game visita prima anche la TU originale che non ha lo shuffle.
rel="JSRF/Sound/CTrtADXStreamManagerXbox.cpp"
raw=(repo/"Jet2Decomp/src"/rel).read_bytes()
assert b"ShuffleRandom(" not in raw and apply_audio_fixups(rel,raw)==raw
rel="JSRF/Sound/PlayerSounds.cpp"
raw=(repo/"src"/rel).read_bytes()
result=apply_audio_fixups(rel,raw)
assert result.count(b"SfxBankToken(this->")==50 and b"NetGhostSound(" not in result
raw=(repo/"Jet2Decomp/src"/rel).read_bytes()
assert apply_audio_fixups(rel,raw)==raw
rel="MUSASHI/RiffReader.cpp"
for origin in ("src","Jet2Decomp/src"):
    result=apply_audio_fixups(rel,(repo/origin/rel).read_bytes())
    assert b"_Mynode" not in result
    assert b"ChunkIt nodeA = this->children.end();" in result
    assert b"nodeA != this->children.end() && nodeB != this->children.end()" in result
rel="MUSASHI/CStreamSound.hpp"
result=apply_audio_fixups(rel,(repo/"Jet2Decomp/src"/rel).read_bytes())
assert result.count(b'extern "C" DWORD GetTickCount();')==1
rel="MUSASHI/CGamepad.hpp"
for origin in ("src","Jet2Decomp/src"):
    if (repo/origin/rel).exists():
        result=apply_audio_fixups(rel,(repo/origin/rel).read_bytes())
        assert result.count(b'#include "legacy_xinput.hpp"')==1
print("JET2_NATIVE32_AUDIO_STAGING_PASS")
