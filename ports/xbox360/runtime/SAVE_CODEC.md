# Payload save canonico LE e I/O locale

Dalle strutture sdData e SaveFile effettive:
- sdData 0x3508, parole 32 bit fino a 0x2a98, HighScores 320×8 byte
  (DWORD score + quattro BYTE stabili), poi DWORD da 0x3498 a fine.
  Float volume serializzati come bit IEEE754; static_assert in SaveData.cpp.
- Slot 0x3560 = key 0x50 + codifica sdData + 8 byte riservati.
  Key checksum otto DWORD LE, rotate/lane/bit rimangono byte.
- Payload file 0xA06C = magic JSRF + header 0x4C con 3 slot metadata +
  tre slot codificati. Firma 20 byte precede il payload.

Nuovo src/JSRF/Files/Xbox360SaveCodec.hpp, indipendente dall'endianness host:
encode/decode sdData e key canonici LE, firma separata già implementata in
host/files.cpp; rotate esplicitamente signed (-128..127, senza dipendere
da signedness di char), verifica permutazioni lane/bit prima degli shift,
checksum prima di pubblicare dati. Gli otto byte trailer generati sono
zero: il desktop leggeva oltre m_SaveData verso il membro successivo, non
rilevante alla lettura. I trailer nei vecchi save possono essere non zero;
vengono verificati nel checksum e ignorati. Highscore quattro BYTE non
vengono invertiti come dword. Buffer scratch allocation via new nothrow,
nessuna grande stack allocation nel codec. Il wrapper CSaveData target
mantiene Random() e ordine delle shuffle originali, packing selected tags
e sanity check preesistenti; Decode fallisce senza sostituire m_SaveData
se checksum/key errati. Il PC usa il codice precedente.

native32_save.py sostituisce solo i tre corpi effettivi CModel.cpp durante
lo staging native BE, senza modificare submodule: LoadGame→HostReadSaveFile,
SaveGame→HostWriteSaveFile, CheckFileSignature→HostCheckSaveFile. Il helper
è fail-fast sugli anchor, test Python standalone PASS. Il build target
deve applicare dopo native32_endian; coordinato con agente build_target.
Aggiungere host/xbox360/save_file_io.cpp alle unità di servizio reali.
Verifica dimensione completa, magic, metadata, chiavi/checksum di tutti
gli slot usati e firma Jet2 esatta prima di restituire dati. Conversione
del solo header file tra nativo e LE, gli slot rimangono stream canonico.
Scrittura su temporanea CREATE_NEW, flush e rename REPLACE_EXISTING:
non sovrascrive una temporanea preesistente, non elimina il save valido
se la verifica/firma/scrittura fallisce. HostMainSavePath limita il
percorso al singolo JSRFDATA.SAV sotto radice U/T save. Non afferma
resistenza assoluta alla perdita di alimentazione; flush e rename sono
i servizi reali disponibili. Firma Xbox originale non verificabile
senza chiave: rifiutata, non aggirata. Nessun formato graffiti payload
né import di save console originale implementato. HostStreamFrames
target usa decode BE senza shift signed e calcolo integer con guard
overflow (header ADX separato, chiesto dall'agente audio).

Test codec: GCC C++17 -Wall -Wextra -Werror -pedantic UBSan/ASan,
ports/xbox360/runtime/save_codec_probe.cpp, fixture LITTLE e BIG
simulata danno stessa codifica: FNV golden 0xa7b5122f, checksum noti
per otto lane, byte HighScores e header slot; rifiuto malformed/truncated
e checksum errati. XENON_SAVECODEC PASS host. Nessuna risorsa gioco.

Test I/O: estendere fonti del gate STORAGE.md con save_file_io.cpp,
storage_probe.cpp ora include save_file_checks.hpp; effettivo host/files,
kernel, xapi, sys, memory services, mock solo raw VM/loader su Linux.
UBSan/ASan PASS: file scritto, esatto header LE, verifica firma, read back
in native, temp collision conserva precedente e temp, rename reale,
corruzione rifiutata senza mutare destinazione. LSan disabilitato causa
ptrace. Sul target integrare run_save_codec_probe(); storage_probe()
ora emette XENON_SAVEFILE PASS oltre a XENON_SAVE e XENON_STORAGE.
Nessuna GHA avviata.
