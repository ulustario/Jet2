# Gruppo renderer reale: archivio esplicito, non link fittizio di un XEX.
# Uso dopo prepare_game.py e target core/bootstrap:
# include(renderer_runtime.cmake)
# jet2_add_renderer_runtime(jet2_game_renderer PREPARED "${JET2_PREPARED}"
#     REPO "${JET2_REPO}" EXISTING jet2_game_core jet2_game_bootstrap)
include_guard(GLOBAL)
function(jet2_add_renderer_runtime name)
  cmake_parse_arguments(R "HOST_ABI_AUDIT" "PREPARED;REPO;CXXFILT" "EXISTING" ${ARGN})
  if(NOT R_PREPARED OR NOT R_REPO)
    message(FATAL_ERROR "renderer: specificare PREPARED e REPO")
  endif()
  set(_source "${R_PREPARED}/src")
  set(_units MeshLists DrawObjects QuadDrawing ShadowVolumes SseHelpers Tangents LinearCurve
      GraphicsInitialize DeviceSetup MGameGL MMath MMatrix CollisionPlane
      MatrixStack MatrixQuaternions DeviceCaps DeviceLights CurveFactory Curves MatrixAngles
      NativeRendererAliases)
  set(_already)
  foreach(_t IN LISTS R_EXISTING)
    if(NOT TARGET "${_t}")
      message(FATAL_ERROR "renderer: target esistente assente: ${_t}")
    endif()
    get_target_property(_sources "${_t}" SOURCES)
    get_target_property(_dir "${_t}" SOURCE_DIR)
    foreach(_s IN LISTS _sources)
      if(NOT _s MATCHES "^\\$<")
        get_filename_component(_abs "${_s}" ABSOLUTE BASE_DIR "${_dir}")
        list(APPEND _already "${_abs}")
      endif()
    endforeach()
  endforeach()
  set(_remaining)
  foreach(_u IN LISTS _units)
    get_filename_component(_p "${_source}/MUSASHI/${_u}.cpp" ABSOLUTE)
    if(NOT EXISTS "${_p}")
      message(FATAL_ERROR "renderer: unità staged assente ${_p}; controllare native32_render_aliases e hook native32_math")
    endif()
    if(NOT _p IN_LIST _already)
      list(APPEND _remaining "${_p}")
    endif()
  endforeach()
  # Compressore S3 originale: stesso quantizer, confine byte LE nativo.
  foreach(_unit XDK/XGraphics/s3_intrf.cpp XDK/XGraphics/s3_quant.cpp)
    get_filename_component(_p "${_source}/${_unit}" ABSOLUTE)
    if(NOT EXISTS "${_p}")
      message(FATAL_ERROR "renderer: compressore staged assente ${_p}")
    endif()
    if(NOT _p IN_LIST _already)
      list(APPEND _remaining "${_p}")
    endif()
  endforeach()
  if(NOT _remaining)
    message(FATAL_ERROR "renderer: tutte le TU già collegate, usare gli archivi esistenti")
  endif()
  add_library("${name}" STATIC ${_remaining})
  target_include_directories("${name}" PRIVATE
    "${R_REPO}/ports/xbox360/game_build/include" "${R_PREPARED}/compat"
    "${R_PREPARED}/compat/jet2_legacy" "${R_REPO}/x64/xbox360"
    "${R_REPO}/x64/include" "${_source}/MUSASHI")
  target_compile_options("${name}" PRIVATE -include xtl_calling.hpp -ffunction-sections -fdata-sections
    -fno-fast-math -ffp-contract=off -frounding-math -fno-strict-aliasing
    -Wno-write-strings -Wno-unknown-pragmas)
  target_compile_definitions("${name}" PRIVATE "__ptr32=")
  set_target_properties("${name}" PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
  if(R_HOST_ABI_AUDIT)
    # Solo inventario ABI LP64: cast originali ptr->DWORD sono nativi su PPC32.
    # Questo archivio non va collegato in un eseguibile desktop.
    target_compile_definitions("${name}" PRIVATE JET2_XBOX360_SIMD_TEST)
    target_compile_options("${name}" PRIVATE -fpermissive)
  else()
    if(NOT COMMAND xsdk_add_xex)
      message(FATAL_ERROR "renderer: richiede toolchain xsdk (oppure HOST_ABI_AUDIT esplicito)")
    endif()
    target_compile_definitions("${name}" PRIVATE JET2_XBOX360_TARGET)
  endif()
  # I consumer possono collegare insieme tutti gli archivi con --start-group
  # se ci sono riferimenti ciclici. Non forziamo il link del main.
  if(R_EXISTING)
    target_link_libraries("${name}" PUBLIC ${R_EXISTING})
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  if(NOT R_CXXFILT)
    find_program(_filt NAMES c++filt REQUIRED)
  else()
    set(_filt "${R_CXXFILT}")
  endif()
  if(NOT CMAKE_NM OR NOT CMAKE_LINKER)
    message(FATAL_ERROR "renderer: toolchain non espone nm/ld")
  endif()
  set(_output "${CMAKE_CURRENT_BINARY_DIR}/${name}-inventory")
  set(_inputs "$<TARGET_FILE:${name}>")
  foreach(_t IN LISTS R_EXISTING)
    get_target_property(_type "${_t}" TYPE)
    if(_type STREQUAL "STATIC_LIBRARY")
      list(APPEND _inputs "$<TARGET_FILE:${_t}>")
    endif()
  endforeach()
  # ld -r obbliga a includere tutte le TU del renderer: rileva duplicati che
  # un semplice link --gc-sections potrebbe nascondere.
  add_custom_target("${name}_inventory"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_output}"
    COMMAND "${CMAKE_LINKER}" -r -o "${_output}/renderer-reloc.o"
      --whole-archive "$<TARGET_FILE:${name}>" --no-whole-archive
    COMMAND "${Python3_EXECUTABLE}" "${R_REPO}/ports/xbox360/game_build/renderer_dependency_report.py"
      --nm "${CMAKE_NM}" --cxxfilt "${_filt}" --output "${_output}/imports.json" ${_inputs}
    DEPENDS "${name}" ${R_EXISTING}
    BYPRODUCTS "${_output}/renderer-reloc.o" "${_output}/imports.json"
    VERBATIM)
endfunction()
