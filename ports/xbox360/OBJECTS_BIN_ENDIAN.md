# StageObj / CarObj .bin
- Actual readStageObj state2→3, readCarObj binHeld→3: container bounded 6/7 gruppi, conserva stato/lifetime BIN.
- Part keys + motion tramite toolkit, collision tree via copia bounded con pointer PPC32, stage record 0..0x11 stride tipizzato da consumer, padding FallingObject 0x30..0x3F copiato raw, box 0x74.
- Rail solo slot originali AddIfNonZero, verifica count/offset e normalizza D3DVECTOR[]; ChildEntry solo chiavi realmente lette dalle ParentRecord (cross-check count). Slot non letti conservati raw nel file, non pubblicati come struct. CarTrack verificato e DWORD, TagData relativo al tag: volume/marks/vertices/optional matrix, padding TagPointBlock raw, reloca una volta.
- No conversione di byte ignoti. Tutte le copie appartengono al buffer originale tramite WideOwn. Test GCC17 syntax e strict raw hook PASS. Runtime e contenuti disco autorizzato ancora non verificati.
