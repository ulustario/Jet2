# Garage.bin / Garage.dat
- Percorso reale FileManager::readGarage (state 2 e 0xE), letture bounded con fileSize.
- BIN: part keys, motion, Roboy 39 record oppure versus 24 MenuCell, vettori, valori stat; indici e lunghezza verificati prima di costruire tabelle.
- DAT: due gruppi di texture e modelli. Raw pixel BC invariato, key registration con rollback, flag originali, model 0xD stage1 key. Copie BIN restano associate al VirtualAlloc originale (WideOwn).
- GetGarage protegge gli indici; desktop invariato.
- Test sintetico disallineato compilato in syntax-only GCC17, strict native32_endian su sorgente raw eseguito. Runtime host/PPC e asset autorizzati restano da verificare. Nessuna GHA avviata.
