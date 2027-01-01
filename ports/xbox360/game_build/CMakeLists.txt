cmake_minimum_required(VERSION 3.25)
project(jet2_xbox360_game_core C CXX)
set(JET2_PREPARED "" CACHE PATH "Directory prodotta da prepare_game.py")
option(JET2_CORE_HOST "Compila solo i test host delle unità reali" OFF)
if(NOT EXISTS "${JET2_PREPARED}/manifest.json")
  message(FATAL_ERROR "Preparare i sorgenti con prepare_game.py --output")
endif()
if(NOT JET2_CORE_HOST AND NOT COMMAND xsdk_add_xex)
  message(FATAL_ERROR "Usare la toolchain xsdk, non quella desktop")
endif()
set(SOURCE "${JET2_PREPARED}/src")
include("${JET2_PREPARED}/core_sources.cmake")
include("${JET2_PREPARED}/bootstrap_sources.cmake")
include("${JET2_PREPARED}/native_data_sources.cmake")
file(READ "${JET2_PREPARED}/manifest.json" JET2_SOURCE_MANIFEST)
string(JSON JET2_HAS_NATIVE_ENDIAN GET "${JET2_SOURCE_MANIFEST}" native_endian)
string(JSON JET2_HAS_NATIVE_RENDERER GET "${JET2_SOURCE_MANIFEST}" native_renderer)
string(JSON JET2_HAS_NATIVE_SAVE GET "${JET2_SOURCE_MANIFEST}" native_save)
string(JSON JET2_HAS_NATIVE_FLOW GET "${JET2_SOURCE_MANIFEST}" native_render_flow)
string(JSON JET2_HAS_NATIVE_ASYNC GET "${JET2_SOURCE_MANIFEST}" native_async)
string(JSON JET2_HAS_NATIVE_AUDIO GET "${JET2_SOURCE_MANIFEST}" native_audio)
string(JSON JET2_HAS_BOOT_FONT GET "${JET2_SOURCE_MANIFEST}" native_boot_font)
string(JSON JET2_HAS_NATIVE_DYNAMIC_TEXEL GET "${JET2_SOURCE_MANIFEST}" native_dynamic_texel)
string(JSON JET2_HAS_NATIVE_XGRAPHICS GET "${JET2_SOURCE_MANIFEST}" native_xgraphics)
set(JET2_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../.." CACHE PATH "Radice repository Jet2")
add_library(jet2_game_core STATIC ${JET2_CORE_SOURCES} guid.cpp)
target_include_directories(jet2_game_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include" "${JET2_PREPARED}/compat" "${JET2_PREPARED}/compat/jet2_legacy"
  "${SOURCE}/JSRF/Core" "${SOURCE}/JSRF/Mission"
  "${SOURCE}/JSRF/Hud" "${SOURCE}/JSRF/Sound" "${SOURCE}/JSRF/Stage")
set_target_properties(jet2_game_core PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
# Il costruttore inline originale viene chiamato da altre unità: deve essere emesso.
target_compile_options(jet2_game_core PRIVATE -include xtl_calling.hpp -fkeep-inline-functions -ffunction-sections -fdata-sections -Wno-write-strings -ffp-contract=off -fno-strict-aliasing)
option(JET2_USE_REAL_MATH "Collega le vere unità MUSASHI e rimuove le fixture matematiche" OFF)
set(JET2_MATH_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../x64" CACHE PATH "Directory CPU native SIMD e legacy")
if(JET2_USE_REAL_MATH)
  if(NOT EXISTS "${JET2_MATH_ROOT}/xbox360/portable_sse.hpp")
    message(FATAL_ERROR "Integrare prima il modulo SIMD nativo")
  endif()
  target_sources(jet2_game_core PRIVATE
    "${SOURCE}/MUSASHI/MMath.cpp" "${SOURCE}/MUSASHI/MMatrix.cpp"
    "${SOURCE}/MUSASHI/CollisionPlane.cpp" "${SOURCE}/MUSASHI/MatrixStack.cpp"
    "${SOURCE}/MUSASHI/MatrixQuaternions.cpp")
  target_include_directories(jet2_game_core PUBLIC "${JET2_MATH_ROOT}/xbox360" "${JET2_MATH_ROOT}/include" "${SOURCE}/MUSASHI")
  target_compile_definitions(jet2_game_core PUBLIC JET2_REAL_MATH)
  target_compile_options(jet2_game_core PRIVATE -frounding-math -fno-fast-math)
  if(JET2_CORE_HOST)
    target_compile_definitions(jet2_game_core PRIVATE JET2_XBOX360_SIMD_TEST)
  endif()
endif()
# I loader raw contengono puntatori a 32 bit. Sono un gate esplicito solo
# dopo lo staging endian, non vengono forzati su host LP64.
if(JET2_HAS_NATIVE_ENDIAN AND NOT JET2_CORE_HOST)
  add_library(jet2_game_native_data STATIC EXCLUDE_FROM_ALL ${JET2_NATIVE_DATA_SOURCES})
  target_link_libraries(jet2_game_native_data PUBLIC jet2_game_core)
  set_target_properties(jet2_game_native_data PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
  target_compile_options(jet2_game_native_data PRIVATE -include xtl_calling.hpp -ffunction-sections -fdata-sections -Wno-write-strings -ffp-contract=off -fno-strict-aliasing)
endif()
add_library(jet2_game_bootstrap STATIC ${JET2_BOOTSTRAP_SOURCES})
target_link_libraries(jet2_game_bootstrap PUBLIC jet2_game_core)
set_target_properties(jet2_game_bootstrap PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_options(jet2_game_bootstrap PRIVATE -include xtl_calling.hpp -ffunction-sections -fdata-sections -Wno-write-strings -ffp-contract=off -fno-strict-aliasing)
# L'eseguibile completo è un gate esplicito, non un test simulato.
if(JET2_HAS_NATIVE_RENDERER)
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/renderer_runtime.cmake")
    message(FATAL_ERROR "Integrare prima renderer_runtime.cmake")
  endif()
  include(renderer_runtime.cmake)
  if(JET2_CORE_HOST)
    jet2_add_renderer_runtime(jet2_game_renderer PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}" EXISTING jet2_game_core jet2_game_bootstrap HOST_ABI_AUDIT)
  else()
    jet2_add_renderer_runtime(jet2_game_renderer PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}" EXISTING jet2_game_core jet2_game_bootstrap)
  endif()
endif()
# Simboli indirizzi del medesimo ELF convertito in XEX. Nessun re-link o debug
# build distinto: permettono di risalire al chiamante da PC/LR di Xenia.
function(jet2_add_bootstrap_symbols name)
  target_link_options("${name}" PRIVATE "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${name}.map")
  add_custom_command(TARGET "${name}" POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}" "-DELF=$<TARGET_FILE:${name}>"
      "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${name}.nm"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/dump_native_symbols.cmake" VERBATIM)
endfunction()
option(JET2_LINK_BOOTSTRAP "Link del main originale con i backend reali" OFF)
option(JET2_BUILD_SYNTHETIC_BOOT "Prova costruttore reale con font sintetico e backend offscreen" OFF)
option(JET2_BUILD_LEGACY_INPUT_PROBE "Prova le classi input originali al confine XAM scriptato" OFF)
option(JET2_BUILD_SYNTHETIC_SEQUENCE "Prova Init/ActSequence reale fino a StartBuildCache" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_LIVE_VISUAL "Prova pixel player live originale" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_LIVE_FLOOR "Prova pavimento e profondità player originale" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_LIVE_SORTED "Prova ordinamento e blending BC2 stage originale" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_LIVE_SORTED AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Live sorted richiede backend offscreen")
endif()
if(JET2_BUILD_SYNTHETIC_TITLE_LIVE_FLOOR AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Live floor richiede backend offscreen")
endif()
if(JET2_BUILD_SYNTHETIC_TITLE_LIVE_VISUAL AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Live visual richiede backend offscreen")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE_LIVE "Prova live porta2/logico4, player e camera originali" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_RECONNECT "Prova riconnessione originale porta2" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_OBJECTIVE "Prova originale live con obiettivo piano singolo" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_GRIND "Prova originale live grind sul rail sintetico" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_LIVE AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title live richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE_REPLAY "Prova replay CMD72 originale, input e teardown" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_MOVEMENT "Prova movimento reale del replay CMD72" OFF)
option(JET2_BUILD_SYNTHETIC_TITLE_MENU_INPUT "Prova pad originale, menu e tre materiali indipendenti" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_MENU_INPUT AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title menu input richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE_STORY "Prova New Game originale fino alla prima missione sintetica e ritorno" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_STORY AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title story richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE_VISUAL "Prova disegno animato originale del titolo" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_VISUAL AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title visual richiede il backend offscreen del costruttore")
endif()
if(JET2_BUILD_SYNTHETIC_TITLE_MOVEMENT AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title movement richiede il backend offscreen del costruttore")
endif()
if(JET2_BUILD_SYNTHETIC_TITLE_REPLAY AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title replay richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE_DEMO_ENTRY "Prova CPlayDemo, camera, titolo e teardown originali" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_DEMO_ENTRY AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title demo richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_LOGO_HANDOFF "Prova sequenza completa loghi e handoff al vero manager titolo" OFF)
if(JET2_BUILD_SYNTHETIC_LOGO_HANDOFF AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Logo handoff richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_LOGO_COLD_CACHE "Prova logo sostenuto e cache originale fredda" OFF)
if(JET2_BUILD_SYNTHETIC_LOGO_COLD_CACHE AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Logo cold cache richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_LOGO_FRAME "Prova primo logo reale con RunFrame" OFF)
if(JET2_BUILD_SYNTHETIC_LOGO_FRAME AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Logo frame richiede il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE_FULL_PRELOAD "Prova CFileLoader originale con 12 risorse e cache MARK" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE_FULL_PRELOAD AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Full preload riusa il backend offscreen del costruttore")
endif()
option(JET2_BUILD_SYNTHETIC_TITLE "Prova CFileLoader originale del titolo" OFF)
if(JET2_BUILD_SYNTHETIC_TITLE AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Title riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
option(JET2_BUILD_SYNTHETIC_DISPLAY "Prova RunFrame con il backend video del candidato" OFF)
if(JET2_BUILD_SYNTHETIC_DISPLAY AND NOT (JET2_BUILD_SYNTHETIC_SEQUENCE AND JET2_BUILD_SYNTHETIC_BOOT AND JET2_LINK_BOOTSTRAP))
  message(FATAL_ERROR "Il test DISPLAY richiede sequenza, boot sintetico e collegamento del main")
endif()
option(JET2_BUILD_SYNTHETIC_MISSION "Prova sequenza missione reale fino a setupProgress 2" OFF)
option(JET2_BUILD_SYNTHETIC_STAGE_FLOOR "Prova collisione floor registrata dal CStage originale" OFF)
if(JET2_BUILD_SYNTHETIC_STAGE_FLOOR AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Stage floor riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
option(JET2_BUILD_SYNTHETIC_STAGE_FRAME "Prova frame originale CStage con cattura offscreen" OFF)
if(JET2_BUILD_SYNTHETIC_STAGE_FRAME AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Stage frame riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
option(JET2_BUILD_SYNTHETIC_CHARACTER_SCRIPT "Prova script missione originale e risorse personaggio" OFF)
if(JET2_BUILD_SYNTHETIC_CHARACTER_SCRIPT AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Character script riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
option(JET2_BUILD_SYNTHETIC_PLAYER_SPAWN "Prova spawn, fisica e rimozione in missione sintetica" OFF)
if(JET2_BUILD_SYNTHETIC_PLAYER_SPAWN AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Player spawn riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
option(JET2_BUILD_SYNTHETIC_STAGE_VISIBILITY "Prova stage reale e regioni dopo setupProgress 3" OFF)
if(JET2_BUILD_SYNTHETIC_STAGE_VISIBILITY AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Stage visibility riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
if(JET2_BUILD_SYNTHETIC_MISSION AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Missione riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
if(JET2_BUILD_SYNTHETIC_SEQUENCE AND NOT JET2_BUILD_SYNTHETIC_BOOT)
  message(FATAL_ERROR "Sequence riusa il backend offscreen del costruttore: abilitare JET2_BUILD_SYNTHETIC_BOOT")
endif()
set(JET2_BOOTSTRAP_LIBRARIES "" CACHE STRING "Ulteriori librerie native reali (nessuna fixture)")
set(JET2_V4X_LIBRARY "" CACHE STRING "Target CMake o archivio Vulkan4Xenon reale")
set(JET2_V4X_ROOT "" CACHE PATH "Directory sorgenti/headers Vulkan4Xenon")
set(JET2_SHADER_PACK_DIR "" CACHE PATH "Shader stock compilati offline con --include-present")
option(JET2_BUILD_NATIVE_SERVICES "Compila gli adattatori kernel, storage e diagnostica reali" OFF)
if(JET2_BUILD_NATIVE_SERVICES OR JET2_LINK_BOOTSTRAP OR JET2_BUILD_SYNTHETIC_BOOT)
  if(JET2_CORE_HOST)
    message(FATAL_ERROR "I servizi reali del gioco richiedono xsdk")
  endif()
  include(native_services.cmake)
  jet2_add_native_services(jet2_360_native_services REPO "${JET2_REPO}")
  set(JET2_WXCI_RUNTIME jet2_360_native_services)
endif()
option(JET2_BUILD_GAME_AUDIO "Compila audio originale e middleware CRI su PPC32" OFF)
if(JET2_BUILD_GAME_AUDIO OR JET2_LINK_BOOTSTRAP OR JET2_BUILD_SYNTHETIC_BOOT)
  if(JET2_CORE_HOST OR NOT JET2_HAS_NATIVE_ENDIAN)
    message(FATAL_ERROR "Audio del gioco: richiede staging endian e xsdk")
  endif()
  include(audio_game_runtime.cmake)
  jet2_add_game_audio_runtime(jet2_game_audio PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}" CORE jet2_game_core EXISTING jet2_game_core jet2_game_native_data jet2_game_bootstrap jet2_game_renderer RUNTIME ${JET2_WXCI_RUNTIME})
endif()
if(JET2_LINK_BOOTSTRAP OR JET2_BUILD_SYNTHETIC_BOOT)
  if(NOT JET2_HAS_BOOT_FONT)
    message(FATAL_ERROR "Integrare prima il caricatore font nativo")
  endif()
  if(NOT JET2_HAS_NATIVE_SAVE)
    message(FATAL_ERROR "Integrare la conversione nativa del salvataggio prima del gioco")
  endif()
  if(NOT JET2_HAS_NATIVE_RENDERER)
    message(FATAL_ERROR "Il gioco richiede renderer reale e --native-renderer")
  endif()
  if(NOT JET2_HAS_NATIVE_ENDIAN OR JET2_CORE_HOST)
    message(FATAL_ERROR "Il gioco richiede staging --native-endian e target PPC32")
  endif()
  if(NOT JET2_USE_REAL_MATH)
    message(FATAL_ERROR "Il gioco richiede le implementazioni originali MUSASHI")
  endif()
  if(NOT JET2_HAS_NATIVE_AUDIO)
    message(FATAL_ERROR "Integrare prima i fixup audio nativi")
  endif()
  if(NOT JET2_HAS_NATIVE_DYNAMIC_TEXEL OR NOT JET2_HAS_NATIVE_XGRAPHICS)
    message(FATAL_ERROR "Integrare prima i writer LE e compressore S3 originale")
  endif()
  if(NOT JET2_HAS_NATIVE_ASYNC)
    message(FATAL_ERROR "Integrare prima il percorso file asincrono nativo")
  endif()
  if(NOT JET2_HAS_NATIVE_FLOW)
    message(FATAL_ERROR "Integrare prima i draw scope originali")
  endif()
  if(NOT JET2_V4X_LIBRARY OR NOT JET2_V4X_ROOT OR NOT JET2_SHADER_PACK_DIR)
    message(FATAL_ERROR "Fornire Vulkan4Xenon reale e shader stock/present generati")
  endif()
  # Le librerie GPU/host sono archivi distinti, quindi gli header Windows
  # non contaminano la ABI di gioco originale.
  include("${JET2_REPO}/ports/xbox360/gpu/gpu_runtime.cmake")
  add_library(jet2_360_gpu STATIC)
  target_compile_definitions(jet2_360_gpu PRIVATE JET2_XBOX360_TARGET "__stdcall=" "__cdecl=" "__fastcall=")
  jet2_add_xenos_gpu_runtime(jet2_360_gpu REPO "${JET2_REPO}" SHADER_PACK "${JET2_SHADER_PACK_DIR}" V4X "${JET2_V4X_LIBRARY}" V4X_ROOT "${JET2_V4X_ROOT}" WIN32_INCLUDE "${JET2_REPO}/host/posix" DISPLAY)
  if(NOT TARGET SDL3::SDL3-static)
    find_package(SDL3 CONFIG REQUIRED)
  endif()
  include("${JET2_REPO}/ports/xbox360/audio_runtime.cmake")
  add_library(jet2_360_host_audio STATIC)
  jet2_add_audio_runtime(jet2_360_host_audio "${JET2_REPO}")
  target_compile_definitions(jet2_360_host_audio PRIVATE "__stdcall=" "__cdecl=" "__fastcall=")
  target_include_directories(jet2_360_host_audio PRIVATE "${JET2_REPO}/host/posix" "${JET2_REPO}/host")
  target_compile_options(jet2_360_host_audio PRIVATE -ffunction-sections -fdata-sections)
  include(host_renderer_runtime.cmake)
  if(JET2_LINK_BOOTSTRAP)
  jet2_add_host_renderer_runtime(jet2_360_host_renderer REPO "${JET2_REPO}" DISPLAY BACKEND jet2_360_gpu EXISTING jet2_game_core jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_360_native_services jet2_game_audio jet2_game_audio_cri jet2_360_host_audio)
  include(native_renderer_regressions.cmake)
  jet2_add_native_xgraphics_probe(jet2_360_native_xgraphics_test REPO "${JET2_REPO}" RENDERER jet2_game_renderer)
  jet2_add_native_preinit_clock_probe(jet2_360_native_preinit_clock_test REPO "${JET2_REPO}" RUNTIME jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES})
  jet2_add_game_audio_init_probe(jet2_game_audio_init_probe PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}" AUDIO jet2_game_audio HOST_AUDIO jet2_360_host_audio RUNTIME jet2_game_core jet2_game_native_data jet2_game_renderer jet2_360_native_services jet2_360_host_renderer jet2_360_gpu ${JET2_BOOTSTRAP_LIBRARIES})
  if(JET2_BUILD_LEGACY_INPUT_PROBE)
    include(legacy_input_probe.cmake)
    jet2_add_legacy_input_probe(jet2_360_legacy_input_test PREPARED "${JET2_PREPARED}" REPO "${JET2_REPO}" AUDIO jet2_game_audio HOST_AUDIO jet2_360_host_audio RUNTIME jet2_game_core jet2_game_native_data jet2_game_renderer jet2_360_native_services jet2_360_host_renderer jet2_360_gpu ${JET2_BOOTSTRAP_LIBRARIES})
  endif()
  add_executable(jet2_360_game "${SOURCE}/JSRF/Jet2.cpp" native_log.cpp)
  target_compile_features(jet2_360_game PRIVATE cxx_std_17)
  target_compile_options(jet2_360_game PRIVATE -ffunction-sections -fdata-sections)
  target_link_libraries(jet2_360_game PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
  target_link_options(jet2_360_game PRIVATE -Wl,--gc-sections)
  target_compile_definitions(jet2_360_game PRIVATE JET2_XBOX360_TARGET "__stdcall=" "__cdecl=" "__fastcall=")
  if(NOT JET2_CORE_HOST)
    xsdk_add_xex(jet2_360_game NAME "Jet2 360 game")
    jet2_add_bootstrap_symbols(jet2_360_game)
  endif()
  endif()
  if(JET2_BUILD_SYNTHETIC_BOOT)
    # È una seconda variante esplicita del dispositivo, non il gioco hardware.
    jet2_add_host_renderer_runtime(jet2_360_host_renderer_boot REPO "${JET2_REPO}" OFFSCREEN XENIA_EXPAND_INDICES BACKEND jet2_360_gpu EXISTING jet2_game_core jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_360_native_services jet2_game_audio jet2_game_audio_cri jet2_360_host_audio)
    add_executable(jet2_360_synthetic_boot synthetic_boot.cpp native_log.cpp)
    target_compile_features(jet2_360_synthetic_boot PRIVATE cxx_std_17)
    target_compile_definitions(jet2_360_synthetic_boot PRIVATE JET2_XBOX360_TARGET "__stdcall=" "__cdecl=" "__fastcall=")
    target_include_directories(jet2_360_synthetic_boot PRIVATE "${SOURCE}")
    target_compile_options(jet2_360_synthetic_boot PRIVATE -ffunction-sections -fdata-sections)
    target_link_libraries(jet2_360_synthetic_boot PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
    target_link_options(jet2_360_synthetic_boot PRIVATE -Wl,--gc-sections)
    xsdk_add_xex(jet2_360_synthetic_boot NAME "Jet2 synthetic boot constructor")
    jet2_add_bootstrap_symbols(jet2_360_synthetic_boot)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(_boot_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-boot")
    add_custom_command(OUTPUT "${_boot_dir}/synthetic_boot_manifest.json"
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py" --out "${_boot_dir}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
      VERBATIM)
    add_custom_target(jet2_360_synthetic_boot_bundle
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_boot.xex" "${_boot_dir}/jet2_360_synthetic_boot.xex"
      DEPENDS jet2_360_synthetic_boot "${_boot_dir}/synthetic_boot_manifest.json"
      VERBATIM)
    if(JET2_BUILD_SYNTHETIC_TITLE)
      # Gate successivo separato: chiama Init e scheduler originali, niente Present.
      add_executable(jet2_360_synthetic_title synthetic_sequence.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_title PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_TITLE "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_title NAME "Jet2 native synthetic title")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title)
      set(_title_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title")
      add_custom_command(OUTPUT "${_title_dir}/synthetic_title_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" --out "${_title_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title.xex" "${_title_dir}/jet2_360_synthetic_title.xex"
        DEPENDS jet2_360_synthetic_title "${_title_dir}/synthetic_title_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_FULL_PRELOAD)
      # Gate successivo separato: chiama Init e scheduler originali, niente Present.
      add_executable(jet2_360_synthetic_title_full_preload synthetic_sequence.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_title_full_preload PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_full_preload PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_TITLE JET2_SYNTHETIC_TITLE_FULL_PRELOAD "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_full_preload PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_full_preload PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_full_preload PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_full_preload PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_title_full_preload NAME "Jet2 native synthetic title full preload")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_full_preload)
      set(_preload_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-full-preload")
      add_custom_command(OUTPUT "${_preload_dir}/synthetic_title_full_preload_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" --out "${_preload_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_full_preload_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_full_preload.xex" "${_preload_dir}/jet2_360_synthetic_title_full_preload.xex"
        DEPENDS jet2_360_synthetic_title_full_preload "${_preload_dir}/synthetic_title_full_preload_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_LOGO_FRAME)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_logo_frame synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_logo_frame PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_logo_frame PRIVATE JET2_XBOX360_TARGET JET2_LOGO_MIDFADE_ONLY "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_logo_frame PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_logo_frame PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_logo_frame PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_logo_frame PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_logo_frame NAME "Jet2 native synthetic logo frame")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_logo_frame)
      set(_logo_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-logo-frame")
      add_custom_command(OUTPUT "${_logo_dir}/synthetic_logo_frame_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" --out "${_logo_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_logo_frame_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_logo_frame.xex" "${_logo_dir}/jet2_360_synthetic_logo_frame.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_logo_dir}/verify_logo_frame.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_logo_frame "${_logo_dir}/synthetic_logo_frame_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_LOGO_COLD_CACHE)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_logo_cold_cache synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_logo_cold_cache PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_logo_cold_cache PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_logo_cold_cache PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_logo_cold_cache PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_logo_cold_cache PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_logo_cold_cache PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_logo_cold_cache NAME "Jet2 native synthetic logo cold cache")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_logo_cold_cache)
      set(_cold_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-logo-cold-cache")
      add_custom_command(OUTPUT "${_cold_dir}/synthetic_logo_frame_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" --out "${_cold_dir}" --full-cache
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_logo_cold_cache_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_logo_cold_cache.xex" "${_cold_dir}/jet2_360_synthetic_logo_cold_cache.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_cold_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_cold_dir}/generate_boot_title_cache.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_logo_cold_cache "${_cold_dir}/synthetic_logo_frame_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_LOGO_HANDOFF)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_logo_handoff synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_logo_handoff PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_logo_handoff PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_logo_handoff PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_logo_handoff PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_logo_handoff PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_logo_handoff PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_logo_handoff NAME "Jet2 native synthetic logo handoff")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_logo_handoff)
      set(_handoff_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-logo-handoff")
      add_custom_command(OUTPUT "${_handoff_dir}/synthetic_logo_frame_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" --out "${_handoff_dir}" --full-cache
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_logo_handoff_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_logo_handoff.xex" "${_handoff_dir}/jet2_360_synthetic_logo_handoff.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_handoff_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_handoff_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_handoff_dir}/verify_logo_handoff.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_logo_handoff "${_handoff_dir}/synthetic_logo_frame_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_DEMO_ENTRY)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_demo_entry synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_title_demo_entry PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_demo_entry PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_demo_entry PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_demo_entry PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_demo_entry PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_demo_entry PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_title_demo_entry NAME "Jet2 native synthetic title demo entry")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_demo_entry)
      set(_demo_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-demo-entry")
      add_custom_command(OUTPUT "${_demo_dir}/synthetic_title_demo_entry_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" --out "${_demo_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_demo_entry_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_demo_entry.xex" "${_demo_dir}/jet2_360_synthetic_title_demo_entry.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_demo_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_demo_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_demo_dir}/verify_logo_handoff.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_demo_entry "${_demo_dir}/synthetic_title_demo_entry_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_VISUAL)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_visual synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_title_visual PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_visual PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_VISUAL "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_visual PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_visual PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_visual PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_visual PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_title_visual NAME "Jet2 native synthetic title visual")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_visual)
      set(_visual_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-visual")
      add_custom_command(OUTPUT "${_visual_dir}/synthetic_title_visual_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_visual.py" --out "${_visual_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_visual_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_visual.xex" "${_visual_dir}/jet2_360_synthetic_title_visual.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_visual_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_visual_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_visual_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_visual.py" "${_visual_dir}/verify_title_visual.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_visual "${_visual_dir}/synthetic_title_visual_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_MENU_INPUT)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_menu_input synthetic_logo_frame.cpp native_log.cpp title_menu_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_menu_input PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_menu_input PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_menu_input PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_menu_input PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_menu_input PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_menu_input PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_menu_input NAME "Jet2 native synthetic title menu input")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_menu_input)
      set(_menu_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-menu-input")
      add_custom_command(OUTPUT "${_menu_dir}/synthetic_title_menu_input_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" --out "${_menu_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_menu_input_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_menu_input.xex" "${_menu_dir}/jet2_360_synthetic_title_menu_input.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_menu_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_menu_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_menu_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_menu_dir}/verify_title_menu_input.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_menu_input "${_menu_dir}/synthetic_title_menu_input_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_STORY)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_story synthetic_logo_frame.cpp native_log.cpp title_menu_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_story PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_story PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_story PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_story PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_story PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_story PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_story NAME "Jet2 native synthetic New Game story")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_story)
      set(_story_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-story")
      add_custom_command(OUTPUT "${_story_dir}/synthetic_title_story_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" --out "${_story_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_story_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_story.xex" "${_story_dir}/jet2_360_synthetic_title_story.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_story_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_story_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_story_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_story_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_story_dir}/verify_title_story.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_story "${_story_dir}/synthetic_title_story_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_LIVE)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_live_story synthetic_logo_frame.cpp native_log.cpp title_live_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_live_story PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_live_story PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_LIVE "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_live_story PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_live_story PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_live_story PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_live_story PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_live_story NAME "Jet2 native synthetic live story")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_live_story)
      set(_live_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-live-story")
      add_custom_command(OUTPUT "${_live_dir}/synthetic_title_live_story_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" --out "${_live_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_stage.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_model.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_live_story_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_live_story.xex" "${_live_dir}/jet2_360_synthetic_title_live_story.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_live_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_live_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_live_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_live_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_live_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${_live_dir}/verify_title_live_story.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_live_story "${_live_dir}/synthetic_title_live_story_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_OBJECTIVE)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_objective synthetic_logo_frame.cpp native_log.cpp title_live_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_objective PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_objective PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_LIVE JET2_SYNTHETIC_TITLE_OBJECTIVE "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_objective PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_objective PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_objective PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_objective PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_objective NAME "Jet2 native synthetic objective")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_objective)
      set(_objective_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-objective")
      add_custom_command(OUTPUT "${_objective_dir}/synthetic_title_objective_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_objective.py" --out "${_objective_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_objective.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_stage.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_model.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_objective_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_objective.xex" "${_objective_dir}/jet2_360_synthetic_title_objective.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_objective_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_objective_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_objective_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_objective_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_objective_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${_objective_dir}/verify_title_live_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_objective.py" "${_objective_dir}/verify_title_objective.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_objective.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_objective "${_objective_dir}/synthetic_title_objective_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_GRIND)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_grind synthetic_logo_frame.cpp native_log.cpp title_live_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_grind PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_grind PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_LIVE JET2_SYNTHETIC_TITLE_GRIND "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_grind PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_grind PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_grind PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_grind PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_grind NAME "Jet2 native synthetic grind")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_grind)
      set(_grind_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-grind")
      add_custom_command(OUTPUT "${_grind_dir}/synthetic_title_grind_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_grind.py" --out "${_grind_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_grind.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_grind_fixture.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_stage.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_model.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_grind_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_grind.xex" "${_grind_dir}/jet2_360_synthetic_title_grind.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_grind_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_grind_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_grind_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_grind_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_grind_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${_grind_dir}/verify_title_live_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_grind.py" "${_grind_dir}/verify_title_grind.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_grind.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_grind "${_grind_dir}/synthetic_title_grind_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_LIVE_VISUAL)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_live_visual synthetic_logo_frame.cpp native_log.cpp title_live_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_live_visual PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_live_visual PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_LIVE JET2_SYNTHETIC_TITLE_LIVE_VISUAL "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_live_visual PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_live_visual PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_live_visual PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_live_visual PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_live_visual NAME "Jet2 native synthetic live visual")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_live_visual)
      set(_live_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-live-visual")
      add_custom_command(OUTPUT "${_live_dir}/synthetic_title_live_visual_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_visual.py" --out "${_live_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_stage.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_model.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_live_visual_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_live_visual.xex" "${_live_dir}/jet2_360_synthetic_title_live_visual.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_live_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_live_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_live_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_live_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_live_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${_live_dir}/verify_title_live_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_visual.py" "${_live_dir}/verify_title_live_visual.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_live_visual "${_live_dir}/synthetic_title_live_visual_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_LIVE_FLOOR)
      # Gate separato: vero pavimento, actor e profondità dopo dissolvenza stock.
      add_executable(jet2_360_synthetic_title_live_floor synthetic_logo_frame.cpp native_log.cpp title_live_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_live_floor PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_live_floor PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_LIVE JET2_SYNTHETIC_TITLE_LIVE_VISUAL JET2_SYNTHETIC_TITLE_LIVE_FLOOR "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_live_floor PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_live_floor PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_live_floor PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_live_floor PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_live_floor NAME "Jet2 native synthetic live floor")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_live_floor)
      set(_floor_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-live-floor")
      add_custom_command(OUTPUT "${_floor_dir}/synthetic_title_live_floor_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_floor.py" --out "${_floor_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_stage.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_model.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_live_floor_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_live_floor.xex" "${_floor_dir}/jet2_360_synthetic_title_live_floor.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_floor_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_floor_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_floor_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_floor_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_floor_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${_floor_dir}/verify_title_live_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_visual.py" "${_floor_dir}/verify_title_live_visual.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_floor.py" "${_floor_dir}/verify_title_live_floor.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_live_floor.py" "${_floor_dir}/verify_live_floor.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_live_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_live_floor "${_floor_dir}/synthetic_title_live_floor_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_LIVE_SORTED)
      # Gate separato: veri StageBin::ListSorted/DrawSorted, BC2 e frame stock.
      add_executable(jet2_360_synthetic_title_live_sorted synthetic_logo_frame.cpp native_log.cpp title_live_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_live_sorted PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_live_sorted PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_LIVE JET2_SYNTHETIC_TITLE_LIVE_VISUAL JET2_SYNTHETIC_TITLE_LIVE_FLOOR JET2_SYNTHETIC_TITLE_LIVE_SORTED "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_live_sorted PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_live_sorted PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_live_sorted PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_live_sorted PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_live_sorted NAME "Jet2 native synthetic live sorted")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_live_sorted)
      set(_sorted_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-live-sorted")
      add_custom_command(OUTPUT "${_sorted_dir}/synthetic_title_live_sorted_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_sorted.py" --out "${_sorted_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_sorted.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_stage.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_live_player_model.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_live_sorted_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_live_sorted.xex" "${_sorted_dir}/jet2_360_synthetic_title_live_sorted.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_sorted_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_sorted_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_sorted_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_sorted_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_sorted_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${_sorted_dir}/verify_title_live_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_visual.py" "${_sorted_dir}/verify_title_live_visual.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_floor.py" "${_sorted_dir}/verify_title_live_floor.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_live_floor.py" "${_sorted_dir}/verify_live_floor.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_sorted.py" "${_sorted_dir}/verify_title_live_sorted.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_live_sorted.py" "${_sorted_dir}/verify_live_sorted.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_sorted.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_live_sorted.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_live_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_visual.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_live_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_live_sorted "${_sorted_dir}/synthetic_title_live_sorted_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_RECONNECT)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_reconnect synthetic_logo_frame.cpp native_log.cpp title_reconnect_pad_fixture.cpp)
      target_compile_features(jet2_360_synthetic_title_reconnect PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_reconnect PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_MENU_INPUT JET2_SYNTHETIC_TITLE_STORY JET2_SYNTHETIC_TITLE_RECONNECT "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_reconnect PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_reconnect PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_reconnect PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_reconnect PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
      xsdk_add_xex(jet2_360_synthetic_title_reconnect NAME "Jet2 native synthetic reconnect")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_reconnect)
      set(_reconnect_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-reconnect")
      add_custom_command(OUTPUT "${_reconnect_dir}/synthetic_title_reconnect_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_reconnect.py" --out "${_reconnect_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_reconnect.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_reconnect_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_reconnect.xex" "${_reconnect_dir}/jet2_360_synthetic_title_reconnect.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_reconnect_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_reconnect_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_reconnect_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${_reconnect_dir}/verify_title_menu_input.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${_reconnect_dir}/verify_title_story.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_reconnect.py" "${_reconnect_dir}/verify_title_reconnect.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_reconnect.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_story.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_menu_input.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_reconnect "${_reconnect_dir}/synthetic_title_reconnect_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_REPLAY)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_replay synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_title_replay PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_replay PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_REPLAY "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_replay PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_replay PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_replay PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_replay PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_title_replay NAME "Jet2 native synthetic title replay")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_replay)
      set(_replay_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-replay")
      add_custom_command(OUTPUT "${_replay_dir}/synthetic_title_replay_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" --out "${_replay_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_replay_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_replay.xex" "${_replay_dir}/jet2_360_synthetic_title_replay.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_replay_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_replay_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_replay_dir}/verify_logo_handoff.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_replay "${_replay_dir}/synthetic_title_replay_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_TITLE_MOVEMENT)
      # Gate separato: RunFrame originale e cattura della transizione del logo.
      add_executable(jet2_360_synthetic_title_movement synthetic_logo_frame.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_title_movement PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_title_movement PRIVATE JET2_XBOX360_TARGET JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF JET2_SYNTHETIC_TITLE_DEMO_ENTRY JET2_SYNTHETIC_TITLE_REPLAY JET2_SYNTHETIC_TITLE_MOVEMENT "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_title_movement PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_title_movement PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_title_movement PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_title_movement PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_title_movement NAME "Jet2 native synthetic title movement")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_title_movement)
      set(_movement_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-title-movement")
      add_custom_command(OUTPUT "${_movement_dir}/synthetic_title_movement_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" --out "${_movement_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_replay.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_demo_entry.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_logo_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_full_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload_actors.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_preload.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_title_movement_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_title_movement.xex" "${_movement_dir}/jet2_360_synthetic_title_movement.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" "${_movement_dir}/verify_logo_frame.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${_movement_dir}/generate_boot_title_cache.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${_movement_dir}/verify_logo_handoff.py"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_movement.py" "${_movement_dir}/verify_title_movement.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_title_movement.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_handoff.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_title_cache.py" "${CMAKE_CURRENT_SOURCE_DIR}/verify_logo_frame.py" jet2_360_synthetic_title_movement "${_movement_dir}/synthetic_title_movement_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_SEQUENCE)
      # Gate successivo separato: chiama Init e scheduler originali, niente Present.
      add_executable(jet2_360_synthetic_sequence synthetic_sequence.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_sequence PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_sequence PRIVATE JET2_XBOX360_TARGET "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_sequence PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_sequence PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_sequence PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_sequence PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_sequence NAME "Jet2 native synthetic sequence")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_sequence)
      set(_sequence_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-sequence")
      add_custom_command(OUTPUT "${_sequence_dir}/synthetic_sequence_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" --out "${_sequence_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_sequence_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_sequence.xex" "${_sequence_dir}/jet2_360_synthetic_sequence.xex"
        DEPENDS jet2_360_synthetic_sequence "${_sequence_dir}/synthetic_sequence_manifest.json"
        VERBATIM)
      if(JET2_BUILD_SYNTHETIC_DISPLAY)
        # Stesse risorse, due eseguibili separati. La variante per console
        # usa esclusivamente il backend WSI con i contatori di interrupt.
        function(jet2_runframe_target variant mode renderer)
          add_executable(jet2_360_synthetic_${variant} synthetic_sequence.cpp native_log.cpp)
          target_compile_features(jet2_360_synthetic_${variant} PRIVATE cxx_std_17)
          target_compile_definitions(jet2_360_synthetic_${variant} PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_${mode} "__stdcall=" "__cdecl=" "__fastcall=")
          target_include_directories(jet2_360_synthetic_${variant} PRIVATE "${SOURCE}")
          target_compile_options(jet2_360_synthetic_${variant} PRIVATE -ffunction-sections -fdata-sections)
          target_link_libraries(jet2_360_synthetic_${variant} PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services ${renderer} jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
          target_link_options(jet2_360_synthetic_${variant} PRIVATE -Wl,--gc-sections)
          xsdk_add_xex(jet2_360_synthetic_${variant} NAME "Jet2 ${variant} boot")
          jet2_add_bootstrap_symbols(jet2_360_synthetic_${variant})
          set(_bundle_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-${variant}")
          add_custom_target(jet2_360_synthetic_${variant}_bundle
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${_sequence_dir}/fixture" "${_bundle_dir}/fixture"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_sequence_dir}/synthetic_sequence_manifest.json" "${_bundle_dir}/synthetic_sequence_manifest.json"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_${variant}.xex" "${_bundle_dir}/jet2_360_synthetic_${variant}.xex"
            DEPENDS jet2_360_synthetic_${variant} "${_sequence_dir}/synthetic_sequence_manifest.json"
            VERBATIM)
        endfunction()
        jet2_runframe_target(display DISPLAY jet2_360_host_renderer)
        jet2_runframe_target(runframe CAPTURE jet2_360_host_renderer_boot)
      endif()
    endif()
    if(JET2_BUILD_SYNTHETIC_MISSION)
      add_executable(jet2_360_synthetic_mission synthetic_mission.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_mission PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_mission PRIVATE JET2_XBOX360_TARGET "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_mission PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_mission PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_mission PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_mission PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_mission NAME "Jet2 native synthetic mission setup")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_mission)
      set(_mission_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-mission")
      add_custom_command(OUTPUT "${_mission_dir}/synthetic_mission_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" --out "${_mission_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_mission_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_mission.xex" "${_mission_dir}/jet2_360_synthetic_mission.xex"
        DEPENDS jet2_360_synthetic_mission "${_mission_dir}/synthetic_mission_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_STAGE_VISIBILITY)
      # Lo stesso harness della missione, variante esplicita: uno stato in piu'.
      # Riusa gli archivi gia' compilati e lascia il gate setupProgress2 intatto.
      add_executable(jet2_360_synthetic_stage_visibility synthetic_mission.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_stage_visibility PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_stage_visibility PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_STAGE_VISIBILITY "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_stage_visibility PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_stage_visibility PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_stage_visibility PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_stage_visibility PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_stage_visibility NAME "Jet2 native synthetic stage visibility")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_stage_visibility)
      set(_visibility_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-stage-visibility")
      add_custom_command(OUTPUT "${_visibility_dir}/synthetic_mission_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" --out "${_visibility_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_stage_visibility_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_stage_visibility.xex" "${_visibility_dir}/jet2_360_synthetic_stage_visibility.xex"
        DEPENDS jet2_360_synthetic_stage_visibility "${_visibility_dir}/synthetic_mission_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_STAGE_FLOOR)
      # Lo stesso harness della missione, variante esplicita: uno stato in piu'.
      # Riusa gli archivi gia' compilati e lascia il gate setupProgress2 intatto.
      add_executable(jet2_360_synthetic_stage_floor synthetic_mission.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_stage_floor PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_stage_floor PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_STAGE_VISIBILITY JET2_SYNTHETIC_STAGE_FLOOR "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_stage_floor PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_stage_floor PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_stage_floor PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_stage_floor PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_stage_floor NAME "Jet2 native synthetic stage floor")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_stage_floor)
      set(_floor_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-stage-floor")
      add_custom_command(OUTPUT "${_floor_dir}/synthetic_mission_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" --out "${_floor_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_stage_floor_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_stage_floor.xex" "${_floor_dir}/jet2_360_synthetic_stage_floor.xex"
        DEPENDS jet2_360_synthetic_stage_floor "${_floor_dir}/synthetic_mission_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_STAGE_FRAME)
      # Lo stesso harness della missione, variante esplicita: uno stato in piu'.
      # Riusa gli archivi gia' compilati e lascia il gate setupProgress2 intatto.
      add_executable(jet2_360_synthetic_stage_frame synthetic_mission.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_stage_frame PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_stage_frame PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_STAGE_VISIBILITY JET2_SYNTHETIC_STAGE_FRAME "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_stage_frame PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_stage_frame PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_stage_frame PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_stage_frame PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_stage_frame NAME "Jet2 native synthetic stage frame")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_stage_frame)
      set(_frame_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-stage-frame")
      add_custom_command(OUTPUT "${_frame_dir}/synthetic_mission_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_frame.py" --out "${_frame_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_frame.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_stage_frame_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_stage_frame.xex" "${_frame_dir}/jet2_360_synthetic_stage_frame.xex"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/verify_stage_frame.py" "${_frame_dir}/verify_stage_frame.py"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/verify_stage_frame.py" jet2_360_synthetic_stage_frame "${_frame_dir}/synthetic_mission_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_CHARACTER_SCRIPT)
      # Lo stesso harness della missione, variante script personaggio distinta.
      # Riusa gli archivi gia' compilati e lascia il gate setupProgress2 intatto.
      add_executable(jet2_360_synthetic_character_script synthetic_mission.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_character_script PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_character_script PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_STAGE_VISIBILITY JET2_SYNTHETIC_CHARACTER_SCRIPT "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_character_script PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_character_script PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_character_script PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_character_script PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_character_script NAME "Jet2 native synthetic character script")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_character_script)
      set(_character_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-character-script")
      add_custom_command(OUTPUT "${_character_dir}/synthetic_mission_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" --out "${_character_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_character_script_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_character_script.xex" "${_character_dir}/jet2_360_synthetic_character_script.xex"
        DEPENDS jet2_360_synthetic_character_script "${_character_dir}/synthetic_mission_manifest.json"
        VERBATIM)
    endif()
    if(JET2_BUILD_SYNTHETIC_PLAYER_SPAWN)
      # CMD73 e CMD77 usano un pacchetto distinto dal test di solo caricamento.
      add_executable(jet2_360_synthetic_player_spawn synthetic_mission.cpp native_log.cpp)
      target_compile_features(jet2_360_synthetic_player_spawn PRIVATE cxx_std_17)
      target_compile_definitions(jet2_360_synthetic_player_spawn PRIVATE JET2_XBOX360_TARGET JET2_SYNTHETIC_STAGE_VISIBILITY JET2_SYNTHETIC_PLAYER_SPAWN "__stdcall=" "__cdecl=" "__fastcall=")
      target_include_directories(jet2_360_synthetic_player_spawn PRIVATE "${SOURCE}")
      target_compile_options(jet2_360_synthetic_player_spawn PRIVATE -ffunction-sections -fdata-sections)
      target_link_libraries(jet2_360_synthetic_player_spawn PRIVATE -Wl,--start-group jet2_game_bootstrap jet2_game_native_data jet2_game_renderer jet2_game_audio jet2_game_audio_cri jet2_game_core jet2_360_native_services jet2_360_host_renderer_boot jet2_360_gpu jet2_360_host_audio ${JET2_BOOTSTRAP_LIBRARIES} -Wl,--end-group)
      target_link_options(jet2_360_synthetic_player_spawn PRIVATE -Wl,--gc-sections)
      xsdk_add_xex(jet2_360_synthetic_player_spawn NAME "Jet2 native synthetic player spawn")
      jet2_add_bootstrap_symbols(jet2_360_synthetic_player_spawn)
      set(_spawn_dir "${CMAKE_CURRENT_BINARY_DIR}/synthetic-player-spawn")
      add_custom_command(OUTPUT "${_spawn_dir}/synthetic_mission_manifest.json"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" --out "${_spawn_dir}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_player_spawn.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_character_script.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_floor.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_stage_visibility.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_mission.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_sequence.py" "${CMAKE_CURRENT_SOURCE_DIR}/generate_boot_font.py"
        VERBATIM)
      add_custom_target(jet2_360_synthetic_player_spawn_bundle
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/jet2_360_synthetic_player_spawn.xex" "${_spawn_dir}/jet2_360_synthetic_player_spawn.xex"
        DEPENDS jet2_360_synthetic_player_spawn "${_spawn_dir}/synthetic_mission_manifest.json"
        VERBATIM)
    endif()
  endif()
endif()
add_executable(jet2_360_game_core_test test_game_core.cpp test_graph.cpp test_regions.cpp test_abi.cpp native_log.cpp)
target_link_libraries(jet2_360_game_core_test PRIVATE jet2_game_core)
# Gli header D3D/DSound includono metodi inline che chiamano i backend.
# GC delle sezioni non referenziate, senza fornire fake implementazioni.
target_link_options(jet2_360_game_core_test PRIVATE -Wl,--gc-sections)
set_target_properties(jet2_360_game_core_test PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
if(JET2_CORE_HOST)
  target_compile_definitions(jet2_360_game_core_test PRIVATE JET2_CORE_HOST)
  enable_testing()
  add_test(NAME jet2_game_core COMMAND jet2_360_game_core_test)
else()
  target_compile_definitions(jet2_game_core PUBLIC JET2_XBOX360_TARGET)
  xsdk_add_xex(jet2_360_game_core_test NAME "Jet2 360 game core")
endif()

# Test dei due getter reali adattati all'ABI, non richiede asset o servizi.
option(JET2_BUILD_GAME_ALIAS_TEST "Verifica semantica getter alias originali" OFF)
if(JET2_BUILD_GAME_ALIAS_TEST)
  if(NOT JET2_HAS_NATIVE_ENDIAN OR NOT JET2_HAS_NATIVE_RENDERER)
    message(FATAL_ERROR "Richiede gli alias nativi nello staging")
  endif()
  add_executable(jet2_360_game_alias_test test_aliases.cpp)
  target_include_directories(jet2_360_game_alias_test PRIVATE "${SOURCE}")
  target_compile_features(jet2_360_game_alias_test PRIVATE cxx_std_17)
  target_compile_options(jet2_360_game_alias_test PRIVATE -include xtl_calling.hpp -ffunction-sections -fdata-sections)
  target_link_options(jet2_360_game_alias_test PRIVATE -Wl,--gc-sections)
  if(JET2_CORE_HOST)
    target_sources(jet2_360_game_alias_test PRIVATE "${SOURCE}/MUSASHI/NativeGameAlias_10.cpp" "${SOURCE}/MUSASHI/NativeGameAlias_13.cpp")
    target_link_libraries(jet2_360_game_alias_test PRIVATE jet2_game_core)
    add_test(NAME jet2_game_aliases COMMAND jet2_360_game_alias_test)
  else()
    target_link_libraries(jet2_360_game_alias_test PRIVATE jet2_game_native_data jet2_game_core)
    xsdk_add_xex(jet2_360_game_alias_test NAME "Jet2 native original aliases")
  endif()
endif()
