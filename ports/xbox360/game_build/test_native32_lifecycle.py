"""Verifica di staging su funzioni reali originali; nessun mock di bootstrap."""
import argparse
from pathlib import Path
from native32_core import apply_core_fixups
from native32_lifecycle import apply_lifecycle_fixups
p=argparse.ArgumentParser()
p.add_argument("decomp_src",type=Path)
args=p.parse_args()
params="JSRF/Player/PlayerParams.cpp"
points=(args.decomp_src/params).read_bytes()
aligned=apply_core_fixups(params,points)
assert aligned.count(b"alignas(16) float g_")==3
assert aligned.replace(b"alignas(16) ",b"")==points.replace(b"\r\n",b"\n")
release="JSRF/Stage/FallingStageObjectsExec.cpp"
curves=apply_core_fixups(release,(args.decomp_src/release).read_bytes())
for name in ("jumpCurve","unusedBlendCurve","blendCurve"):
    assert f"this->{name} && this->{name}->Release()".encode() in curves
out={}
for rel in ("JSRF/Musashi.cpp","JSRF/Event/ActMan.cpp","JSRF/Jet2.cpp"):
    raw=(args.decomp_src/rel).read_bytes()
    staged=apply_core_fixups(rel,raw)
    result=apply_lifecycle_fixups(rel,staged)
    assert result!=staged,rel
    out[rel]=result.decode("latin-1")
    try:
        apply_lifecycle_fixups(rel,b"changed source")
    except RuntimeError:
        pass
    else:
        raise AssertionError(f"Mismatch non rilevato {rel}")
musashi=out["JSRF/Musashi.cpp"]
dtor=musashi.split("CMusashi::~CMusashi() {",1)[1].split("// Address:",1)[0]
assert "while (g_soundSystem->Release())" not in dtor
assert "while (g_pMGameGLInterface->Release())" not in dtor
order=["drop(this->buffer,","ShutdownAdx();","drop(g_soundSystem,","if(!HostShutdownAudio())","if(!HostShutdownRendererWorkers())","drop(g_gammaRamp,",
       "drop(this->shockRingShader,","drop(g_quadBatch,","drop(g_drawFactory,",
       "drop(g_lpTimesNewRoman,","drop(g_inputManager,","setVBlankCallback((D3DVBLANKCALLBACK)-1)",
       "drop(g_pMGameGLInterface,","MMatrix_Uninitialize();","UninitializeSinCos();","KernelDrainEndedThreads();"]
assert [dtor.index(x) for x in order] == sorted(dtor.index(x) for x in order)
assert 'extern "C" bool HostShutdownAudio();' in musashi
assert 'extern "C" bool HostShutdownRendererWorkers();' in musashi
assert 'Jet2LifecycleFault("JSRF SHUTDOWN: renderer worker teardown failed");\n        return;' in dtor
assert 'Jet2LifecycleFault("JSRF SHUTDOWN: audio worker teardown failed");\n        return;' in dtor
assert "required shader creation failed" in musashi
assert "vertex buffer unlock failed" in musashi
act=out["JSRF/Event/ActMan.cpp"]
dtor=act.split("CActMan::~CActMan() {",1)[1].split("// Address:",1)[0]
order=["freeCurrentFile();","erase(sequence);","erase(adx);","erase(sound);","erase(files);",
       "while(m_lpActExecRoot)erase(m_lpActExecRoot);","ReleaseTexture(m_renderTargetKey1)",
       "ReleaseTexture(m_renderTargetKey0)","delete g_lpMusashi;"]
assert [dtor.index(x) for x in order] == sorted(dtor.index(x) for x in order)
assert "this->m_renderTargetKey0=0xffffffffu;" in act
assert "if(this->m_renderTargetKey1==0xffffffffu)" in act
assert "m_lpActTbl[id]==leaf" in act
main=out["JSRF/Jet2.cpp"]
assert main.count("check_boot_media()")==1
assert main.index("check_boot_media()")<main.index("new CActMan")<main.index("->RunMainLoop()")
assert "return Jet2LifecycleClean() ? result : -1;" in out["JSRF/Jet2.cpp"]
assert apply_lifecycle_fixups("JSRF/Other.cpp",b"irrelevant")==b"irrelevant"
print("PASS: strict source lifecycle staging, ownership order, partial-init and ID bounds")
