# Gate target-only dei provider già compilati: non crea codec/clock alternativi.
include_guard(GLOBAL)
function(jet2_native_regression_base name repo source)
  if(NOT COMMAND xsdk_add_xex OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "I gate renderer richiedono xsdk PPC32, non host LP64")
  endif()
  if(NOT EXISTS "${repo}/ports/xbox360/simd/${source}")
    message(FATAL_ERROR "Sorgente gate renderer assente: ${source}")
  endif()
  add_executable("${name}" EXCLUDE_FROM_ALL "${repo}/ports/xbox360/simd/${source}")
  target_compile_features("${name}" PRIVATE cxx_std_17)
  target_compile_definitions("${name}" PRIVATE JET2_XBOX360_TARGET)
  target_compile_options("${name}" PRIVATE -ffunction-sections -fdata-sections -UNDEBUG
      -fno-fast-math -ffp-contract=off -frounding-math)
  target_link_options("${name}" PRIVATE -Wl,--gc-sections)
endfunction()

function(jet2_add_native_xgraphics_probe name)
  cmake_parse_arguments(R "" "REPO;RENDERER" "" ${ARGN})
  if(NOT R_REPO OR NOT R_RENDERER OR NOT TARGET "${R_RENDERER}")
    message(FATAL_ERROR "xgraphics probe: specificare REPO e archivio renderer staged")
  endif()
  # Riutilizza la stessa TU s3_intrf/s3_quant del gioco, non ricompila
  # una copia del compressore con una preparazione differente.
  jet2_native_regression_base("${name}" "${R_REPO}" native_texel_target_probe.cpp)
  target_sources("${name}" PRIVATE "${R_REPO}/ports/xbox360/simd/native_xgraphics_regression.cpp")
  target_compile_definitions("${name}" PRIVATE JET2_NATIVE_XGRAPHICS_TEST_NO_MAIN)
  target_link_libraries("${name}" PRIVATE "${R_RENDERER}")
  xsdk_add_xex("${name}" NAME "Jet2 native XGraphics")
endfunction()

function(jet2_add_native_preinit_clock_probe name)
  cmake_parse_arguments(R "" "REPO" "RUNTIME" ${ARGN})
  if(NOT R_REPO OR NOT R_RUNTIME)
    message(FATAL_ERROR "clock probe: fornire i provider renderer/kernel effettivi")
  endif()
  jet2_native_regression_base("${name}" "${R_REPO}" native_preinit_clock_target_probe.cpp)
  target_sources("${name}" PRIVATE "${R_REPO}/ports/xbox360/simd/native_preinit_clock_regression.cpp")
  target_compile_definitions("${name}" PRIVATE JET2_NATIVE_PREINIT_CLOCK_TEST_NO_MAIN)
  # Link degli stessi archivi del gioco (anche DISPLAY/GPU se usati).
  # Il gate chiama il branch pre-device: non apre WSI né simula vblank.
  target_link_libraries("${name}" PRIVATE -Wl,--start-group ${R_RUNTIME} -Wl,--end-group)
  # Mappa e simboli del medesimo ELF che produce l'XEX, per PC/LR di un crash guest.
  target_link_options("${name}" PRIVATE "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${name}.map")
  xsdk_add_xex("${name}" NAME "Jet2 preinit QPC clock")
  add_custom_command(TARGET "${name}" POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}" "-DELF=$<TARGET_FILE:${name}>"
      "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/${name}.nm"
      -P "${R_REPO}/ports/xbox360/game_build/dump_native_symbols.cmake" VERBATIM)
endfunction()
