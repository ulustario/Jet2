# Collegamento renderer al main reale

```cmake
include("${JET2_REPO}/ports/xbox360/gpu/gpu_runtime.cmake")
jet2_add_xenos_gpu_runtime(jet2_game
    REPO "${JET2_REPO}"
    SHADER_PACK "${XENOS_SHADER_PACK_DIR}"
    V4X "${V4X_ROOT}/build/libvulkan4xenon.a"
    V4X_ROOT "${V4X_ROOT}"
    WIN32_INCLUDE "${TARGET_WIN32_INCLUDE}"
    DISPLAY)
```

SHADER_PACK deve essere già stato generato con --include-present per la
factory fisica e ScaledCopy. V4X può essere anche un target CMake esistente
che propaga i propri include. WIN32_INCLUDE facoltativo quando l'overlay
è già nel target. Il provider aggiunge gpu_xenos.cpp e le due unità C del
bundle e del lookup; non aggiunge probe, main, mock o SDL. Non tocca le
altre unità host (device/shaders/textures ecc.) che il main originale
compila già. Il caller definisce JET2_XBOX360_TARGET e sceglie la factory
CreateXenosDisplay(false) su hardware oppure, soltanto per collaudo
offscreen, CreateXenosOffscreen(true). DISPLAY abilita il codice reale
WSI/ScaledCopy, non apre il display durante CMake né crea present fittizio.

Il pack privato da copia legittima è rifiutato in GitHub Actions. Build
pubblica senza asset, con bundle pubblico. La funzione rifiuta input
incompleti e doppio collegamento allo stesso target.
