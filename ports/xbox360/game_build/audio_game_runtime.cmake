# Libreria audio/input del gioco originale. Richiede project(... C CXX),
# staging --native-endian e host audio nativo; nessuna fixture.
function(jet2_add_game_audio_runtime target)
  cmake_parse_arguments(GAME_AUDIO "" "PREPARED;REPO;CORE" "EXISTING;RUNTIME;INIT_RUNTIME" ${ARGN})
  if(NOT COMMAND xsdk_add_xex)
    message(FATAL_ERROR "Game audio: richiesto PPC32 xsdk")
  endif()
  if(NOT GAME_AUDIO_PREPARED OR NOT GAME_AUDIO_REPO OR NOT GAME_AUDIO_CORE)
    message(FATAL_ERROR "Game audio: fornire PREPARED REPO CORE")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(src "${GAME_AUDIO_PREPARED}/src")
  set(gen "${CMAKE_CURRENT_BINARY_DIR}/${target}_cri")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${GAME_AUDIO_REPO}/ports/xbox360/game_build/audio_prepare.py"
      --src "${src}/CRI" --out "${gen}"
      --commons "${GAME_AUDIO_REPO}/Jet2Decomp/src/CRI/data_00269A40.asm"
      COMMAND_ERROR_IS_FATAL ANY)
  file(GLOB cri CONFIGURE_DEPENDS "${gen}/*.c")
  set(game_names
    JSRF/Sound/CTrtADXStreamManagerXbox.cpp JSRF/Sound/CSoundSources.cpp
    JSRF/Sound/CStageSoundQueue.cpp JSRF/Sound/SoundBankPlay.cpp
    JSRF/Sound/SoundPosition3D.cpp JSRF/Sound/TrtSoundXbox.cpp
    JSRF/Sound/PlayerSounds.cpp JSRF/Sound/NetSounds.cpp
    MUSASHI/CMGameSound8.cpp MUSASHI/CSoundBuffer.cpp MUSASHI/CStreamSound.cpp
    MUSASHI/CWave.cpp MUSASHI/RiffEntryPoints.cpp MUSASHI/RiffFileFactory.cpp
    MUSASHI/RiffReader.cpp MUSASHI/SoundBufferPlayback.cpp MUSASHI/SoundFactoryFunctions.cpp
    MUSASHI/SoundManager.cpp MUSASHI/SoundSystemFactory.cpp
    MUSASHI/StreamSoundControl.cpp MUSASHI/StreamSoundOpen.cpp MUSASHI/StreamSoundRelease.cpp
    MUSASHI/CMGameInput8.cpp MUSASHI/CDirectInput8.cpp MUSASHI/CDirectInput8Factory.cpp
    MUSASHI/CGamepad.cpp MUSASHI/InputManager.cpp MUSASHI/InputManagerFactory.cpp
    MUSASHI/InputEntryPoints.cpp MUSASHI/CInputDevice.cpp MUSASHI/CInputTracker.cpp
    MUSASHI/CControllerItem.cpp MUSASHI/Controller.cpp MUSASHI/DeviceObject.cpp
    MUSASHI/InputStateTables.cpp MUSASHI/CEventGroup.cpp
    MUSASHI/FileStream.cpp MUSASHI/StreamFactory.cpp MUSASHI/StreamFactoryEntries.cpp
    MUSASHI/CMemStream.cpp MUSASHI/MemStreamEntryPoints.cpp MUSASHI/MemStreamFactory.cpp
    MUSASHI/CWindowedStream.cpp MUSASHI/LoopingStream.cpp)
  set(game)
  foreach(name IN LISTS game_names)
    set(file "${src}/${name}")
    if(NOT EXISTS "${file}")
      message(FATAL_ERROR "Game audio staging missing: ${file}")
    endif()
    list(APPEND game "${file}")
  endforeach()
  # Le librerie gia' selezionate conservano la proprieta' di ogni TU.
  foreach(other IN LISTS GAME_AUDIO_EXISTING)
    if(TARGET "${other}")
      get_target_property(existing "${other}" SOURCES)
      foreach(file IN LISTS existing)
        list(REMOVE_ITEM game "${file}")
      endforeach()
    endif()
  endforeach()
  add_library(${target}_cri STATIC ${cri})
  set_target_properties(${target}_cri PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES C_EXTENSIONS YES)
  target_include_directories(${target}_cri PRIVATE
    "${GAME_AUDIO_REPO}/ports/xbox360/game_build/cri_abi"
    "${GAME_AUDIO_REPO}/host/posix" "${GAME_AUDIO_PREPARED}/compat" "${src}/CRI")
  target_compile_definitions(${target}_cri PRIVATE JET2_XBOX360_TARGET=1)
  target_compile_options(${target}_cri PRIVATE -include xtl.h -ffunction-sections -fdata-sections -fno-strict-aliasing
      -Wno-error=int-conversion -Wno-error=incompatible-pointer-types -Wno-unknown-pragmas)
  # Probe target indipendente dal gioco: stessi oggetti CRI, solo numeri sintetici.
  add_executable(${target}_codec_probe "${GAME_AUDIO_REPO}/ports/xbox360/audio_input/adx_codec_test.c")
  target_include_directories(${target}_codec_probe PRIVATE "${src}/CRI")
  target_compile_options(${target}_codec_probe PRIVATE -UNDEBUG)
  target_compile_definitions(${target}_codec_probe PRIVATE JET2_XBOX360_TARGET=1)
  target_link_libraries(${target}_codec_probe PRIVATE ${target}_cri m)
  target_link_options(${target}_codec_probe PRIVATE -Wl,--gc-sections)
  xsdk_add_xex(${target}_codec_probe NAME "Jet2 ADX numeric probe")
  if(GAME_AUDIO_RUNTIME)
    add_executable(${target}_wxci_probe "${GAME_AUDIO_REPO}/ports/xbox360/audio_probe/wxci_native_probe.cpp")
    target_include_directories(${target}_wxci_probe PRIVATE "${GAME_AUDIO_REPO}/host/posix" "${GAME_AUDIO_REPO}/host")
    target_compile_features(${target}_wxci_probe PRIVATE cxx_std_20)
    target_compile_definitions(${target}_wxci_probe PRIVATE JET2_XBOX360_TARGET=1 "__stdcall=" "__cdecl=")
    target_compile_options(${target}_wxci_probe PRIVATE -ffunction-sections -fdata-sections)
    target_link_libraries(${target}_wxci_probe PRIVATE -Wl,--start-group ${target}_cri ${GAME_AUDIO_RUNTIME} -Wl,--end-group)
    target_link_options(${target}_wxci_probe PRIVATE -Wl,--gc-sections)
    xsdk_add_xex(${target}_wxci_probe NAME "Jet2 native WXCI probe")
  endif()
  add_library(${target} STATIC ${game})
  target_link_libraries(${target} PUBLIC ${GAME_AUDIO_CORE} ${target}_cri)
  target_compile_features(${target} PRIVATE cxx_std_17)
  target_compile_definitions(${target} PRIVATE JET2_XBOX360_TARGET=1)
  target_compile_options(${target} PRIVATE -include xtl_calling.hpp -ffunction-sections -fdata-sections
      -Wno-write-strings -ffp-contract=off -fno-strict-aliasing)
  # Gate opzionale con renderer/timer e servizi nativi reali. Nessun mock.
  if(GAME_AUDIO_INIT_RUNTIME)
    find_package(SDL3 CONFIG REQUIRED)
    add_executable(${target}_init_probe
        "${GAME_AUDIO_REPO}/ports/xbox360/audio_probe/game_audio_init_probe.cpp")
    set_source_files_properties("${GAME_AUDIO_REPO}/ports/xbox360/audio_probe/game_audio_init_probe.cpp"
      PROPERTIES COMPILE_OPTIONS "-include;xtl_calling.hpp")
    target_include_directories(${target}_init_probe PRIVATE "${src}"
      "${GAME_AUDIO_REPO}/host/posix" "${GAME_AUDIO_REPO}/host")
    target_compile_definitions(${target}_init_probe PRIVATE JET2_XBOX360_TARGET=1 "__stdcall=" "__cdecl=")
    target_compile_options(${target}_init_probe PRIVATE -ffunction-sections -fdata-sections)
    target_link_libraries(${target}_init_probe PRIVATE -Wl,--start-group ${target}
         ${target}_cri ${GAME_AUDIO_INIT_RUNTIME} ${GAME_AUDIO_RUNTIME} -Wl,--end-group)
    target_link_options(${target}_init_probe PRIVATE -Wl,--gc-sections)
    include("${GAME_AUDIO_REPO}/ports/xbox360/audio_runtime.cmake")
    jet2_add_audio_runtime(${target}_init_probe "${GAME_AUDIO_REPO}")
    xsdk_add_xex(${target}_init_probe NAME "Jet2 native sound init")
  endif()
endfunction()
