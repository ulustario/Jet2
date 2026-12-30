# File system Xbox 360: layer Win32 esistente

Target `JET2_XBOX360_TARGET`: usa xSDK file/stdio e il kernel Jet2 esistente.
Nessun emulatore di FATX e nessun dato del gioco. Non si modificano i reader.
- Native converte i separatori e lascia risolvere drive e case ai servizi xsdk/FATX.
  Sul PC rimane la ricerca in cartella esistente.
- CreateFileW controlla disposition/nome, KernelReadFile/WriteFile controllano
  pointer, quantità rappresentabile da ssize_t e offset di OVERLAPPED
  rappresentabile da off_t (anche estremità). SetFilePointerEx controlla
  il metodo e il range off_t. Zero write non entra in loop. Il contratto Win32
  già implementato è I/O sincrono, callback ReadFileEx al successivo wait alertable.
- sys_paths.cpp fornisce sys::Executable dal simbolo reale ExLoadedCommandLine.
  Il loader xsdk passa il nome XEX, spesso fra virgolette; usiamo game:/nome
  anche se il working directory cambia. Senza nome restituisce solo game:/,
  non un eseguibile inventato. GetTempPathW default game:/ invece di /tmp.
  Non è garantito che un medium di sola lettura (es. DVD) consenta salvataggi.
- Il filesystem non convalida i singoli formati, e non promette accesso
  contemporaneo allo stesso file da thread diversi in presenza di CloseHandle:
  rimane il contratto di lifetime/serializzazione del chiamante.
  Non implementa game media, save path definitivi, process launch, crash report.

Test host: GCC C++20, target macro, ff/fdata-sections e gc-sections,
sanitizer UBSan e ASan, collegando i veri `host/posix/kernel.cpp`,
`host/xbox360/sys_runtime.cpp`, `sys_paths.cpp`, `memory_services.cpp`,
`memory_query_native.cpp`, `ports/xbox360/memory/query_native_mock.cpp`,
`ports/xbox360/runtime/filesystem_probe.cpp` e `filesystem_host_support.cpp`.
Definire JET2_FS_HOST_TEST. Mock del simbolo ExLoadedCommandLine, usa filesystem
Linux reale in una cartella temporanea vuota; test di lettura/scrittura, seek,
pread/pwrite non avanzano il cursore, offset overflow rifiutato, truncate,
copy, listing, stdio e cleanup. PASS. Anche syntax check desktop senza macro PASS.
LSan disabilitato perché il sandbox non consente il ptrace.

Target: add kernel.cpp, sys_runtime.cpp, sys_paths.cpp, memory_services.cpp,
memory_query_native.cpp, filesystem_probe.cpp, macro JET2_XBOX360_TARGET=1 e
JET2_INTEGRATED_PROBE (se parte del probe comune), include host/posix e host,
con -ffunction-sections -fdata-sections -Wl,--gc-sections. Collegare
HostFatal del probe se necessario e chiamare run_filesystem_probe().
Il probe crea una cartella nuova `game:/jet2_fs_probe` e soli due binari di
7/4 byte, elimina i propri file; se la cartella già esiste si ferma senza
modificarla. Il marker atteso è XENON_FS PASS. Test Xenia ancora da eseguire.
