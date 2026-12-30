# Gate XEX isolato; riusa gli archivi già costruiti per il gioco.
# Solo le due chiamate XAM di hardware sono scriptate mediante ld --wrap.
function(jet2_add_legacy_input_probe target)
  cmake_parse_arguments(INPUT "" "PREPARED;REPO;AUDIO;HOST_AUDIO" "RUNTIME" ${ARGN})
  if(NOT COMMAND xsdk_add_xex OR NOT INPUT_PREPARED OR NOT INPUT_REPO OR
     NOT TARGET "${INPUT_AUDIO}" OR NOT TARGET "${INPUT_HOST_AUDIO}" OR NOT INPUT_RUNTIME)
    message(FATAL_ERROR "Legacy input: servono xsdk, staging e archivi originali/provider reali")
  endif()
  set(_probe "${INPUT_REPO}/ports/xbox360/game_build/legacy_input_game_probe.cpp")
  add_executable(${target}
    "${_probe}"
    "${INPUT_REPO}/ports/xbox360/game_build/legacy_input_xam_fixture.cpp"
    "${INPUT_REPO}/ports/xbox360/game_build/native_log.cpp")
  # Separare header XTL della TU originale da xsdk/kernel.h della fixture.
  set_source_files_properties("${_probe}" PROPERTIES COMPILE_OPTIONS "-include;xtl_calling.hpp")
  target_include_directories(${target} PRIVATE "${INPUT_PREPARED}/src")
  target_compile_definitions(${target} PRIVATE JET2_XBOX360_TARGET=1 "__stdcall=" "__cdecl=" "__fastcall=")
  target_compile_features(${target} PRIVATE cxx_std_17)
  target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
  target_link_libraries(${target} PRIVATE -Wl,--start-group ${INPUT_AUDIO}
     ${INPUT_AUDIO}_cri ${INPUT_HOST_AUDIO} ${INPUT_RUNTIME} -Wl,--end-group)
  target_link_options(${target} PRIVATE -Wl,--gc-sections -Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState)
  xsdk_add_xex(${target} NAME "Jet2 native legacy input game boundary")
endfunction()
