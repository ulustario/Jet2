# Integrazione nello staging PPC32

`native32_math.py` è il punto unico delle due correzioni header native, già usate da prepare_math.py. Nel ciclo inventory di prepare_game.py (dopo scelta effettiva del sorgente, prima di calcolare lo SHA dei byte staged), applicare:

```py
from native32_math import apply_header_fixups, apply_unit_fixups
# importare build.py dal root con il procedimento già utilizzato per staging:
data = apply_header_fixups(rel, data)
data = apply_unit_fixups(rel, data, build.replace_asm_functions, build.functions)
```

Per evitare letture e trasformazioni doppie, invocare soltanto una volta per ogni file finale (dopo precedenza overlay). Conservare separatamente lo SHA originale nel manifest se necessario. Usiamo il parser e le sostituzioni assembly di Jet2 già presenti, senza widening x64 o modifiche endian ai file di gioco. Le unità math supportate sono MMath, MMatrix, CollisionPlane, SseHelpers, MeshLists, Tangents e LinearCurve; non sono automaticamente tutte linkabili finché dipendono da grafica/COM. Non cambiare la lista positiva di compilazione prima dei test individuali.

Nota mesh: gli indici osso di SkinVertices/SkinPositions sono nei bit 0..15 del DWORD nativo a +0x10; TransformVerticesByBone/PositionsByBone usa il low byte del DWORD nativo a +0x0C. I buffer di vertici FVF da disco richiedono normalizzazione del DWORD little-endian al confine loader, non ulteriore swap nel SIMD. Colori packed restano numeri, il backend effettua poi eventuale conversione GPU separata.
