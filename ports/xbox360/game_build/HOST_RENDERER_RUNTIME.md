# Dispositivo nativo D3D8: primo gruppo reale (archivio, non XEX)

`jet2_add_host_renderer_runtime(<name> REPO <path> [OFFSCREEN BACKEND <gpu-target>]
[XENIA_EXPAND_INDICES] [EXISTING <archives>...])` in
`ports/xbox360/game_build/host_renderer_runtime.cmake` costruisce **host/device.cpp e host/shaders.cpp reali**.
La modalità OFFSCREEN è esplicita, collega la factory Xenos dell'adapter GPU; l'opzione di espansione
indici è riservata alla prova Xenia. Senza OFFSCREEN la compilazione/inventario resta disponibile,
ma InitDevice termina con errore esplicito perché il display fisico non è stato integrato.
L'adapter offscreen non supporta ancora EndFrame/Present: non usarlo per dichiarare avvio del gioco.

`<name>_inventory` include interamente gli archivi selezionati con ld -r (duplicati forti sono errori),
quindi pubblica gli import residui con lo stesso report del gruppo renderer del gioco.
Non creare definizioni fittizie né usare --allow-multiple-definition.

- Niente SDL sul target. OutputSize usa le dimensioni configurate; niente finestra o HDR desktop.
- ShaderFor non avvia la compilazione asincrona desktop: usa il pacchetto backend reale; se manca uno shader,
  fallisce con diagnostica, non restituisce un falso successo. È previsto un solo thread per il backend iniziale.
- Il vecchio hash desktop usa un moltiplicatore 128 bit e un vettore da 64 byte. La variante nativa riproduce
  esattamente Fold e l'accumulo delle otto lane con uint64_t e memcpy, senza dipendere da __int128.
  È un hash di parole *native* per cache in memoria, non un formato file canonico cross-endian.
- L'allocatore guest verifica overflow e allineamento; il profiling x86 specifico dei cicli non viene
  dichiarato disponibile su Xenon. Il timing gameplay non cambia.
- Test `ports/xbox360/simd/native_hash_regression.cpp`: 15 fixture LE/BE, buffer disallineato, fold di
  casi limite e 10.000 confronti con prodotto 128 bit quando disponibile. Main escludibile con
  JET2_NATIVE_HASH_TEST_NO_MAIN. Host UBSan PASS; ulteriore confronto con il vettore originale
  HashBytes per 4.097 lunghezze (0..4096) PASS. Test PPC/Xenia ancora da eseguire.
- Compilazione e link parziale dei due TU reali verificati con GCC14 host LP64; nessun errore
  di compilazione, nessun duplicato fra i due TU. Questo non verifica ABI PPC32.

## Dipendenze rimaste dal link parziale effettivo

1. D3D__RenderState, D3D__TextureState, D3D__IndexData: definizioni reali del livello globale guest/host,
   verificare che esista un solo provider (non includere alla cieca host/globals.cpp, che ha anche
   altri globali delle versioni desktop).
2. Texture: XDecodeTexture, XLevelSize/Pitch/Offset, XTextureBytes, XBitsPerPixel, XIsLinear/Compressed,
   HostGetTexture, HostTextureFrame/Touched/Missions, HostDecodeSheets, g_textureEpoch dal percorso
   host/textures.cpp nativo (GPU agent).
3. Shader: tutti i generatori Fixed/ProgramVertexSource, PixelSource, MakePixelKey e interprete
   RunVertexProgram sono risolti da host/shaders.cpp, rimangono i generatori Snow* e
   SNOW_CONSTANTS_SOURCE dal modulo snow reale. Non servono stub di shader.
4. Motore: g_projectionBuffer, g_viewVolume (renderer), HostCurrentDrawAction, HostDrawActionObject,
   HostPlayerState/Views, HostStateHash, HostLoadMenuSeconds (glue/game); verificare firme originali.
5. Piattaforma: KernelCreateThread, WaitableTimer, Sleep, Events, SRW lock, QueryPerformance,
   thread handles, filesystem wide path, Log/Fatal, IsBadReadPtr, g_options. Collegarsi ai veri provider
   xsdk/host e usare il report finale. Restano da separare funzioni desktop diagnostiche/online e
   controllo frame (HostNetCancel/net::*, HostLog*, HostPngSave, HostScriptTick, HostSyncFrame,
   HostDiscordFrame, HostPumpMessages, HostSaveDisplayOptions, HostSpecs e player/input).
6. gpu::CreateXenosOffscreen è risolto esclusivamente dal backend vero, non da stub.
