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
print("JET2_NATIVE32_AUDIO_STAGING_PASS")
