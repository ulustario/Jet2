"""Controllo degli anchor del fix pad su sorgenti originali fissati."""
import argparse
from pathlib import Path
from native32_core import apply_core_fixups

p=argparse.ArgumentParser(description=__doc__)
p.add_argument("decomp_src",type=Path)
p.add_argument("--out",type=Path,help="directory opzionale delle quattro unità adattate")
a=p.parse_args()
for name in ("CPlayerInput","PadHost","PlayerRumble","Rumble","CMission"):
    rel=f"JSRF/{'Mission' if name=='CMission' else 'Input'}/{name}.cpp"
    raw=(a.decomp_src/rel).read_bytes()
    result=apply_core_fixups(rel,raw)
    assert result!=raw and b'#include "native_pad_select.hpp"' in result
    if name=="CPlayerInput":
        assert raw.count(b"g_inputs[pad].")==9 and result.count(b"padInput->")==9
        assert b"g_inputs[pad]" not in result and b"g_padIndices[this->controller]" not in result
        assert b"case 0:\n\t\t\tcase 2:\n\t\t\t\tif (const Inputs* padInput" in result
        assert b"UINT g_padIndices[8] = { 0, 1, 2, 3, 4, 0, 0, 0 };" in raw and b"UINT g_padIndices[8] = { 0, 1, 2, 3, 4, 0, 0, 0 };" in result
    elif name=="PadHost":
        assert b'#include "native_pad_words.hpp"' in result and result.count(b"LegacyPadWord(&pad->buttons")==3
        assert b"pad->buttonsB >>" not in result
        assert b"g_activeControllerInput = jet2::xbox360::SnapshotActivePad(g_inputs, g_activeController);" in result
        assert b"g_activeControllerInput = g_inputs[g_activeController];" not in result
        assert b"Inputs g_inputs[4] = { 0 };" in result and b"Inputs g_activeControllerInput = { 0 };" in result
    elif name=="PlayerRumble":
        assert b"MapPlayerPad(g_padIndices, state->controller); logical >= 0" in result
    elif name=="CMission":
        assert raw.count(b"g_inputs[state->controller]")==3 and b"g_inputs[state->controller]" not in result
        assert result.count(b"SelectLogicalPad(g_inputs, g_activeControllerInput, state->controller)")==2
        assert result.count(b"ResolvePhysicalPort(static_cast<UINT>(state->controller), g_activeController)")==2
        # Estrarre le due funzioni identiche all'unità staged, senza riscrivere il test.
        start=result.index(b"BOOL FindPressedController(UINT * out) {")
        end=result.index(b"// Non-base fields of the key recorder",start)
        if a.out:
            a.out.mkdir(parents=True,exist_ok=True)
            (a.out/"mission_pad_readers.inc").write_bytes(result[start:end])
    else:
        assert b"SelectRumblePort(controller, g_activeController)" in result and b"if (physical < 0) return;" in result
    try:apply_core_fixups(rel,b"unexpected source")
    except RuntimeError:pass
    else:raise AssertionError(f"anchor must reject changed source: {rel}")
    if a.out:
        a.out.mkdir(parents=True,exist_ok=True)
        (a.out/(name+".cpp")).write_bytes(result)
print("JET2_NATIVE_ACTIVE_PAD_STAGING PASS: exact five original input/rumble/mission source units")
