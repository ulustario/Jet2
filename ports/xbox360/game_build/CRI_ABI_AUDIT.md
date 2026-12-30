# Audit ABI C CRI

Il generatore corregge firme C incoerenti della decompilazione (distruzione
SJD/LSC/STM, setup RNA, interfacce filesystem e callback server) mantenendo
gli stessi puntatori/valori PPC32. Le dimensioni native sono vincolate con
_Static_assert: WXCI 336, ADX talk 168, SJD 156, RNA 164, DS 48, LSC 1080.
I commons restano le allocazioni originali. Le dichiarazioni libc legacy
ridondanti usano ora gli header standard, non un ABI ipotetico.
I tre callsite del simbolo NoOp (documentato corpo vuoto in Jet2Decomp/docs/open.md)
eliminano esplicitamente quella chiamata, senza inventare servizi.
Il C shim dichiara ExitThread/GetTickCount/lstrcmpiA e il vblank D3D reale.
Il secondo worker vsync usa lock owner/cooperativo e wake come il primo.

Verifica pre-target: tutte le TU CRI (originali e overlay del ramo, trasformate,
fold esclusi) passano gcc -std=gnu11 -fsyntax-only su host LP64 con gli
assert ABI esclusi e gcc -m32 -ffreestanding -fsyntax-only con gli assert
ABI attivi e dichiarazioni CRT equivalenti; non è cross-compilazione PPC.
Per le conversioni puntatore/intero ancora proprie del sorgente decompilato
si mantengono avvisi, non disabilitati. Gli errori di funzioni implicite
restano errori. Il vero build target con xsdk e log Xenia resta indispensabile.
