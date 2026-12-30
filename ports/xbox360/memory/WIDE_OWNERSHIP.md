# Lifetime dei record Wide su Xbox 360

Audit del flusso effettivo:
- FileManager::BeginReadFromPath in Jet2Decomp/src/JSRF/Files/FileTypeReaders.cpp
  alloca VirtualAlloc, read sincrono/overlapped e release VirtualFree: mission,
  titolo/demo finale, motion/camera e altri lettori Wide ereditano il
  callback WideBlockFreed dal backend memory_abi.cpp già esistente.
- HostDiscFileWhole/HostDiscFileOriginal erano malloc. Il target usa soltanto
  VirtualAlloc; HostDiscFileFree con VirtualFree. Tutti i chiamanti visibili
  usano HostDiscFileFree (skins, NetDoors::GuestFile) oppure mantengono dati
  a vita di processo (Europe executable e NetDoors story pickups). Non mixare
  questa coppia con free/new/delete. PC invariato.
- Le copie native di PlayerStats/PlayerTables costruite dal port BE sono
  sorgente di WideBuildPlayerSphere/WideBuildFrameFlags: WideOwnSized
  registra la dimensione **esatta** della copia, consentendo release dei
  figli prima del delete della copia. Integrazione concordata con agente
  endian, helper owner a 3 argomenti e commit 79499c46... esterno a questo delta.
- Un buffer nativo esterno a VirtualAlloc/XAPI e non figlio di WideOwnSized
  deve chiamare esplicitamente WideBlockFreed(base,size) prima del suo free.
  Il registro non forza tutti i puntatori sorgente nella VM arena: alcuni
  sono legittimi interior pointer di copie native. Il chiamante deve
  serializzare loading/release e non registrare un grafo ciclico.

host/xbox360/wide_ownership.cpp esporta WideOwn, WideOwnSized e WideBlockFreed
reali. Target macro esclude solo il vecchio registro dal WideFiles.cpp
desktop, dove WideOwnSized delega al precedente WideOwn e CRT globale.
Il nuovo registro ha mutex, vettore ordinato + set di unicità, confronti
senza from+size overflow. Ripetizione stesso source/built idempotente,
dimensione contraddittoria o altro owner rifiutati esplicitamente. Registro
di vita processo (anche durante distruttori statici). Estrazione batch 64
sotto lock, callback HostMissionBuiltFreed e operator delete nativi fuori lock.
Rilascia ricorsivamente i derivati registrati da blocchi built con size nota.
Non fa una falsa promessa di intercettare tutti i malloc/new globali.

host/xapi_names.cpp: GlobalAlloc, RtlAllocateHeap, HeapAlloc e dichiarazione
HostHeapAlloc usano size_t nativo target invece dell'argomento legacy 64 bit;
l'ABI PPC32 non deve ricevere un argomento a 64 bit. LocalFree torna il
puntatore se HostHeapFree rifiuta (nullptr solo in caso di successo).
Mac/Windows/Linux branch invariati. x64/include/xtl.h usa SIZE_T e GlobalFree
alias LocalFree. GPTR zero è conservato dal GameHeap.

Test host reale wrapper WideOwn/WideOwnSized/WideBlockFreed con tipi nativi
e mock solo KernelVirtualAlloc/Free/ReadFile: source 128B, copia nativa 32B,
figli nested, free ordine figlio→parent, fallimento read/short read libera
source via VM, 512 record concorrenti. UBSan e ASan PASS (LSan disabilitato
per ptrace). Test puro registro: 137 record (più batch), duplicate/mismatch,
nested release, callback reentrante, UINTPTR_MAX, PASS. Test bridge XAPI
collega xapi_names.cpp, watch.cpp, game_heap.cpp reali con GC sections e
stub solo WideBlockFreed; verifica SIZE_T e zero GPTR, provenance:
UBSan PASS. Desktop xapi_names syntax PASS.

Target: per bootstrap collegare wide_ownership.cpp insieme a memory_abi.cpp,
game_heap.cpp e watch.cpp (HostMissionBuiltFreed reale). Non collegare
il vecchio CRT globale. Il probe puro registry wrapper-free in
ports/xbox360/memory/wide_ownership_probe.cpp usa solo header e pthread:
run_wide_ownership_probe(), marker XENON_WIDEOWN PASS. Può convivere
con i callback di test degli altri probe, non linkare wide_ownership.cpp
nella stessa suite se definisce già WideBlockFreed. Test target non eseguito.
