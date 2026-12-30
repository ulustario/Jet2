# Compila il dispositivo D3D8 originale di Jet2 e il traduttore HLSL reale.
# Nessun SDL e nessuna API fittizia. ARCHIVIO: non è ancora un XEX.
include_guard(GLOBAL)
function(jet2_add_host_renderer_runtime name)
  cmake_parse_arguments(R "HOST_ABI_AUDIT;OFFSCREEN;DISPLAY;XENIA_EXPAND_INDICES" "REPO;BACKEND" "EXISTING" ${ARGN})
  if(NOT R_REPO)
    message(FATAL_ERROR "host renderer: REPO obbligatorio")
  endif()
  if(NOT R_HOST_ABI_AUDIT AND NOT COMMAND xsdk_add_xex)
    message(FATAL_ERROR "host renderer: richiede xsdk (o HOST_ABI_AUDIT esplicito)")
  endif()
  if(R_XENIA_EXPAND_INDICES AND NOT R_OFFSCREEN)
    message(FATAL_ERROR "host renderer: espansione Xenia solo per test offscreen")
  endif()
  if(R_OFFSCREEN AND R_DISPLAY)
    message(FATAL_ERROR "host renderer: OFFSCREEN e DISPLAY incompatibili")
  endif()
  if((R_OFFSCREEN OR R_DISPLAY) AND (NOT R_BACKEND OR NOT TARGET "${R_BACKEND}"))
    message(FATAL_ERROR "host renderer: specificare target backend Xenos reale per OFFSCREEN o DISPLAY")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(_generated "${CMAKE_CURRENT_BINARY_DIR}/${name}-generated")
  add_custom_command(OUTPUT "${_generated}/fvf_host.inc"
    COMMAND "${Python3_EXECUTABLE}" "${R_REPO}/ports/xbox360/simd/prepare_fvf_fetch.py" --out "${_generated}"
    WORKING_DIRECTORY "${R_REPO}"
    DEPENDS "${R_REPO}/ports/xbox360/simd/prepare_fvf_fetch.py" "${R_REPO}/host/device.cpp" "${R_REPO}/build.py"
    VERBATIM)
  add_library("${name}" STATIC
    "${R_REPO}/host/device.cpp" "${R_REPO}/host/shaders.cpp"
    "${R_REPO}/host/globals.cpp" "${R_REPO}/host/textures.cpp" "${R_REPO}/host/snow.cpp"
    "${R_REPO}/host/xbox360/video_options.cpp" "${_generated}/fvf_host.inc")
  target_include_directories("${name}" BEFORE PRIVATE "${R_REPO}/host/posix" "${R_REPO}/host" "${_generated}")
  target_compile_definitions("${name}" PRIVATE JET2_XBOX360_TARGET "__stdcall=" "__cdecl=" "__fastcall=")
  set_target_properties("${name}" PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES)
  target_compile_options("${name}" PRIVATE -ffunction-sections -fdata-sections -fno-fast-math -ffp-contract=off)
  if(R_OFFSCREEN)
    target_compile_definitions("${name}" PRIVATE JET2_XBOX360_OFFSCREEN_RENDERER)
    target_link_libraries("${name}" PUBLIC "${R_BACKEND}")
  elseif(R_DISPLAY)
    target_compile_definitions("${name}" PRIVATE JET2_XBOX360_DISPLAY_RENDERER)
    target_link_libraries("${name}" PUBLIC "${R_BACKEND}")
  endif()
  if(R_XENIA_EXPAND_INDICES)
    target_compile_definitions("${name}" PRIVATE JET2_XENIA_EXPAND_INDICES)
  endif()
  set(_archives "$<TARGET_FILE:${name}>")
  set(_deps "${name}")
  foreach(_t IN LISTS R_EXISTING R_BACKEND)
    if(NOT TARGET "${_t}")
      message(FATAL_ERROR "host renderer: provider assente ${_t}")
    endif()
    get_target_property(_kind "${_t}" TYPE)
    if(_kind STREQUAL "STATIC_LIBRARY")
      list(APPEND _archives "$<TARGET_FILE:${_t}>")
      list(APPEND _deps "${_t}")
    endif()
  endforeach()
  list(REMOVE_DUPLICATES _archives)
  list(REMOVE_DUPLICATES _deps)
  find_program(_filt NAMES c++filt REQUIRED)
  if(NOT CMAKE_NM OR NOT CMAKE_LINKER)
    message(FATAL_ERROR "host renderer: toolchain non espone nm/ld")
  endif()
  set(_out "${CMAKE_CURRENT_BINARY_DIR}/${name}-inventory")
  # Link parziale di tutti i provider selezionati: evidenzia duplicati reali,
  # poi inventaria gli import ancora irrisolti. Non nasconde simboli mancanti.
  add_custom_target("${name}_inventory"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_out}"
    COMMAND "${CMAKE_LINKER}" -r -o "${_out}/renderer-reloc.o"
      --whole-archive ${_archives} --no-whole-archive
    COMMAND "${Python3_EXECUTABLE}" "${R_REPO}/ports/xbox360/game_build/renderer_dependency_report.py"
      --nm "${CMAKE_NM}" --cxxfilt "${_filt}" --output "${_out}/imports.json" ${_archives}
    DEPENDS ${_deps}
    BYPRODUCTS "${_out}/renderer-reloc.o" "${_out}/imports.json"
    VERBATIM)
endfunction()
