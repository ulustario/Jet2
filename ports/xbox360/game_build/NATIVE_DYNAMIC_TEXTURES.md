# Texture dinamiche / compressore originale S3 PPC

Il gioco usa **byte BGRA LE canonici** nelle superfici durante Lock:
ColourPicker e GraffitiMenuEditor scrivono direttamente canali BYTE,
GraffitiMenuPictures e TagSave copiano DWORD/WORD senza interpretazione
numerica da/a buffer save. Non fare swap globale delle superfici.

- native32_dynamic_texel.apply_dynamic_texel_fixups(rel,text): call sites
  MGameGL (FillBits scrive texel numeriche LE, bpp tabella originale
  g_memoryFormats e non pitch, pitch padding intatto; copy surface
  width/height e 8/16/32 bit reali; Unlock aggiorna cache, libera copia
  posseduta), GraphicsInitialize (mode0 wait VBlank reale),
  GraffitiMenuPictures (copia TGA disallineata a offset 0x12 via memcpy)
  e GraffitiTagSave (CompressPicture interpreta solo savedPicture RGB565
  mediante load16 LE; i buffer save restano canonici).
- native32_xgraphics.apply_xgraphics_fixups(rel,text): XDK/XGraphics/s3_intrf.cpp
  e s3_quant.cpp originali già nel submodule. Mantiene algoritmo e
  quantizzatori S3 CodeRGBBlock/CodeAlphaBlock; bsf→ctz, pixel load e BC
  store LE (index alpha 24 bit esatti), pitch/overflow/bordi mip parziali.
  Accetta le sole flags 0/1 osservate nel gioco; altre esplicitamente
  E_INVALIDARG. Formati DXT1/2/4 e input lineari originali da pixeljar.hpp,
  nessun header SDK esterno. Corregge edge case endpoint 0xffff e candidati
  alpha vuoti. XGCompressRect è la vera funzione richieste dal gioco,
  non un encoder mock. Quantizzatore statico originale: chiamate seriali.
- Agganciare entrambi gli helper dopo gli altri fixup dello staging nativo.
  renderer_runtime.cmake compila s3_intrf/s3_quant staged, esclude eventuali
  duplicati già in core. Include native_texel_le.hpp e native_xgraphics_abi.hpp.
- Test `native_xgraphics_regression.cpp` collega i due TU reali;
  marker JET2_NATIVE_XGRAPHICS PASS, main escludibile con
  JET2_NATIVE_XGRAPHICS_TEST_NO_MAIN. Host ASan+UBSan PASS (LSan disabilitato
  perché ambiente ptrace) con decode reale skin::DecodeBlock:
  BC1/2/3, alpha, RGB565, colori estremi, mip 1×2, pitch padding, input
  disallineati e flags/extent invalidi.
- Confronto di riferimento reale su host x86: 256 immagini 8×8,
  3 formati con flag osservate, 3072 blocchi, output byte-identico
  con algoritmo originale adattato solo sintassi/bsf (PASS). Ripetibile
  con verify_xgraphics_reference.py. L'originale reference non è per PPC.
- Syntax host ABI audit reale delle unità MGameGL, GraphicsInitialize,
  GraffitiMenuPictures PASS. TagSave audit vecchio manca solo
  dichiarazioni save/signature già fornite dal vero servizio CPU;
  richiede build PPC finale (non modificati i meccanismi save).
- Limiti: dati originali/gameplay graffiti e GPU readback reale
  non ancora testati. I file locali restano firmati col servizio
  Jet2 nativo; i payload pixel rimangono LE; header/layers/view save
  numerici sono altra responsabilità (serializzazione metadata).
