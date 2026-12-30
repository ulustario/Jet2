cmake_minimum_required(VERSION 3.25)
project(jet2_xenos_offscreen C CXX)
if(NOT DEFINED V4X_ROOT)
    message(FATAL_ERROR "V4X_ROOT deve puntare a vulkan4xenon compilato")
endif()
add_executable(jet2_xenos_offscreen xenos_offscreen_probe.cpp)
set_target_properties(jet2_xenos_offscreen PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_options(jet2_xenos_offscreen PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_offscreen PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_offscreen PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_offscreen NAME "Jet2 Xenos offscreen")

# Usa esclusivamente il bundle sintetico della revisione fissata, non asset del gioco.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(TRIANGLE_BUNDLE "${CMAKE_CURRENT_BINARY_DIR}/triangle_bundle.c")
add_custom_command(OUTPUT "${TRIANGLE_BUNDLE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/extract_triangle_bundle.py"
        "${V4X_ROOT}/tests/shaders.c" "${TRIANGLE_BUNDLE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/extract_triangle_bundle.py" "${V4X_ROOT}/tests/shaders.c"
    VERBATIM)
add_executable(jet2_xenos_triangle xenos_offscreen_probe.cpp "${TRIANGLE_BUNDLE}")
set_target_properties(jet2_xenos_triangle PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_definitions(jet2_xenos_triangle PRIVATE JET2_XENOS_TRIANGLE_PROBE)
target_compile_options(jet2_xenos_triangle PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_triangle PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_triangle PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_triangle NAME "Jet2 Xenos triangle")

set(TEXTURE_BUNDLE "${CMAKE_CURRENT_BINARY_DIR}/texture_bundle.c")
add_custom_command(OUTPUT "${TEXTURE_BUNDLE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/extract_texture_bundle.py"
        "${V4X_ROOT}/tests/shaders.c" "${TEXTURE_BUNDLE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/extract_texture_bundle.py" "${V4X_ROOT}/tests/shaders.c"
    VERBATIM)
add_executable(jet2_xenos_texture xenos_offscreen_probe.cpp "${TEXTURE_BUNDLE}")
set_target_properties(jet2_xenos_texture PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_definitions(jet2_xenos_texture PRIVATE JET2_XENOS_TEXTURE_PROBE)
target_compile_options(jet2_xenos_texture PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_texture PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_texture PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_texture NAME "Jet2 Xenos texture")

add_executable(jet2_xenos_geometry xenos_offscreen_probe.cpp "${TRIANGLE_BUNDLE}")
set_target_properties(jet2_xenos_geometry PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_definitions(jet2_xenos_geometry PRIVATE JET2_XENOS_GEOMETRY_PROBE)
target_compile_options(jet2_xenos_geometry PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_geometry PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_geometry PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_geometry NAME "Jet2 Xenos geometry")

# Il compiler DXC host è esplicito e pin verificato dal workflow.
# Nessun download automatico o alternativa silenziosa al GLSL.
set(XENOS_DXC "" CACHE FILEPATH "DXC host pinned")
set(XENOS_SPIRV_VAL "" CACHE FILEPATH "spirv-val host")
if(XENOS_DXC AND XENOS_SPIRV_VAL)
    set(HLSL_SHADERS "${CMAKE_CURRENT_BINARY_DIR}/hlsl_texture_shaders.c")
    set(HLSL_MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/hlsl_texture_manifest.json")
    add_custom_command(OUTPUT "${HLSL_SHADERS}" "${HLSL_MANIFEST}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/compile_hlsl_xenos.py"
            --dxc "${XENOS_DXC}" --spirv-val "${XENOS_SPIRV_VAL}" --expect-fixture
            --vert "${CMAKE_CURRENT_SOURCE_DIR}/hlsl_texture.vert.hlsl"
            --frag "${CMAKE_CURRENT_SOURCE_DIR}/hlsl_texture.frag.hlsl"
            --output "${HLSL_SHADERS}" --manifest "${HLSL_MANIFEST}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/compile_hlsl_xenos.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/hlsl_texture.vert.hlsl" "${CMAKE_CURRENT_SOURCE_DIR}/hlsl_texture.frag.hlsl"
            "${XENOS_DXC}" "${XENOS_SPIRV_VAL}"
        VERBATIM)
    add_executable(jet2_xenos_hlsl xenos_offscreen_probe.cpp "${HLSL_SHADERS}")
    set_target_properties(jet2_xenos_hlsl PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_definitions(jet2_xenos_hlsl PRIVATE JET2_XENOS_TEXTURE_PROBE JET2_XENOS_HLSL_PROBE)
    target_compile_options(jet2_xenos_hlsl PRIVATE -Wall -Wextra -Werror)
    target_include_directories(jet2_xenos_hlsl PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_hlsl PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_hlsl NAME "Jet2 Xenos HLSL")
elseif(XENOS_DXC OR XENOS_SPIRV_VAL)
    message(FATAL_ERROR "Per gate HLSL servono sia XENOS_DXC sia XENOS_SPIRV_VAL")
endif()

add_executable(jet2_xenos_geometry_diag xenos_offscreen_probe.cpp "${TRIANGLE_BUNDLE}")
set_target_properties(jet2_xenos_geometry_diag PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_definitions(jet2_xenos_geometry_diag PRIVATE JET2_XENOS_GEOMETRY_PROBE JET2_XENOS_GEOMETRY_DIAG)
target_compile_options(jet2_xenos_geometry_diag PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_geometry_diag PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_geometry_diag PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_geometry_diag NAME "Jet2 geometry diagnostics")

add_executable(jet2_xenos_index_diag xenos_offscreen_probe.cpp "${TRIANGLE_BUNDLE}")
set_target_properties(jet2_xenos_index_diag PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_definitions(jet2_xenos_index_diag PRIVATE JET2_XENOS_GEOMETRY_PROBE JET2_XENOS_GEOMETRY_DIAG JET2_XENOS_INDEX_DIAG)
target_compile_options(jet2_xenos_index_diag PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_index_diag PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_index_diag PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_index_diag NAME "Jet2 index diagnostics")

add_executable(jet2_xenos_geometry_expanded xenos_offscreen_probe.cpp "${TRIANGLE_BUNDLE}")
set_target_properties(jet2_xenos_geometry_expanded PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
target_compile_definitions(jet2_xenos_geometry_expanded PRIVATE JET2_XENOS_GEOMETRY_PROBE JET2_XENOS_GEOMETRY_EXPANDED)
target_compile_options(jet2_xenos_geometry_expanded PRIVATE -Wall -Wextra -Werror)
target_include_directories(jet2_xenos_geometry_expanded PRIVATE "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
target_link_libraries(jet2_xenos_geometry_expanded PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
xsdk_add_xex(jet2_xenos_geometry_expanded NAME "Jet2 expanded geometry")

# Pacchetto reale generato offline; non si aggiunge agli executable fixture.
set(XENOS_SHADER_PACK_DIR "" CACHE PATH "Directory output pack_shader_catalog.py")
if(XENOS_SHADER_PACK_DIR)
    add_executable(jet2_xenos_shader_pack xenos_shader_pack_probe.cpp
        "${XENOS_SHADER_PACK_DIR}/jet2_shader_bundle.c"
        "${XENOS_SHADER_PACK_DIR}/jet2_shader_lookup.c")
    set_target_properties(jet2_xenos_shader_pack PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_options(jet2_xenos_shader_pack PRIVATE -Wall -Wextra -Werror)
    target_include_directories(jet2_xenos_shader_pack PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${XENOS_SHADER_PACK_DIR}"
        "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_shader_pack PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_shader_pack NAME "Jet2 native shader pack")
endif()

# Il win32 ABI include è il vero overlay Xbox 360 del progetto.
set(XENOS_GPU_DEVICE_WIN32_INCLUDE "" CACHE PATH "Target Win32 ABI header directory")
if(XENOS_SHADER_PACK_DIR AND XENOS_GPU_DEVICE_WIN32_INCLUDE)
    add_executable(jet2_xenos_gpu_device xenos_gpu_device_probe.cpp
        "../../../host/xbox360/gpu_xenos.cpp"
        "${XENOS_SHADER_PACK_DIR}/jet2_shader_bundle.c"
        "${XENOS_SHADER_PACK_DIR}/jet2_shader_lookup.c")
    set_target_properties(jet2_xenos_gpu_device PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_options(jet2_xenos_gpu_device PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    target_include_directories(jet2_xenos_gpu_device PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${XENOS_SHADER_PACK_DIR}"
        "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_gpu_device PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_gpu_device NAME "Jet2 Xenos Device resource gate")
endif()

# Fixture end-to-end con vero gpu::Device/Draw e HLSL reali sintetici.
set(XENOS_XOST_ROOT "" CACHE PATH "xenos-toolchain compilato sul build host")
if(XENOS_DXC AND XENOS_SPIRV_VAL AND XENOS_XOST_ROOT AND XENOS_GPU_DEVICE_WIN32_INCLUDE)
    set(FIXTURE_PACK "${CMAKE_CURRENT_BINARY_DIR}/device_fixture_pack")
    set(FIXTURE_BUNDLE "${FIXTURE_PACK}/jet2_shader_bundle.c")
    set(FIXTURE_LOOKUP "${FIXTURE_PACK}/jet2_shader_lookup.c")
    add_custom_command(OUTPUT "${FIXTURE_BUNDLE}" "${FIXTURE_LOOKUP}"
        "${FIXTURE_PACK}/jet2_shader_bundle.h" "${FIXTURE_PACK}/jet2_shader_pack_sample.h"
        "${FIXTURE_PACK}/jet2_present_sources.h"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_device_fixture.py"
            --dxc "${XENOS_DXC}" --spirv-val "${XENOS_SPIRV_VAL}" --v4x "${V4X_ROOT}"
            --xost "${XENOS_XOST_ROOT}" --out "${FIXTURE_PACK}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_device_fixture.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/compile_hlsl_xenos.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/pack_shader_catalog.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/hlsl_texture.vert.hlsl"
            "${CMAKE_CURRENT_SOURCE_DIR}/hlsl_texture.frag.hlsl"
            "${V4X_ROOT}/tools/build_shaders.py"
        VERBATIM)
    add_executable(jet2_xenos_gpu_device_draw xenos_gpu_device_draw_probe.cpp
        "../../../host/xbox360/gpu_xenos.cpp" "${FIXTURE_BUNDLE}" "${FIXTURE_LOOKUP}")
    set_target_properties(jet2_xenos_gpu_device_draw PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_options(jet2_xenos_gpu_device_draw PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    target_include_directories(jet2_xenos_gpu_device_draw PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${FIXTURE_PACK}"
        "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_gpu_device_draw PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_gpu_device_draw NAME "Jet2 Xenos Device draw gate")
    add_executable(jet2_xenos_gpu_device_compose xenos_gpu_device_compose_probe.cpp
        "../../../host/xbox360/gpu_xenos.cpp" "${FIXTURE_BUNDLE}" "${FIXTURE_LOOKUP}")
    set_target_properties(jet2_xenos_gpu_device_compose PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_definitions(jet2_xenos_gpu_device_compose PRIVATE JET2_XENOS_DISPLAY)
    target_sources(jet2_xenos_gpu_device_compose PRIVATE xenos_present_native.c)
    target_compile_options(jet2_xenos_gpu_device_compose PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    target_include_directories(jet2_xenos_gpu_device_compose PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${FIXTURE_PACK}"
        "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_gpu_device_compose PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_gpu_device_compose NAME "Jet2 Xenos Device compositor gate")
    add_executable(jet2_xenos_gpu_capture xenos_gpu_capture_probe.cpp
        "../../../host/xbox360/gpu_xenos.cpp" "${FIXTURE_BUNDLE}" "${FIXTURE_LOOKUP}")
    set_target_properties(jet2_xenos_gpu_capture PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_definitions(jet2_xenos_gpu_capture PRIVATE JET2_XENOS_DISPLAY)
    target_sources(jet2_xenos_gpu_capture PRIVATE xenos_present_native.c)
    target_compile_options(jet2_xenos_gpu_capture PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    target_include_directories(jet2_xenos_gpu_capture PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${FIXTURE_PACK}"
        "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_gpu_capture PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_gpu_capture NAME "Jet2 Xenos offscreen capture")
    add_executable(jet2_xenos_gpu_device_stencil xenos_gpu_device_stencil_probe.cpp
        "../../../host/xbox360/gpu_xenos.cpp" "${FIXTURE_BUNDLE}" "${FIXTURE_LOOKUP}")
    set_target_properties(jet2_xenos_gpu_device_stencil PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    target_compile_options(jet2_xenos_gpu_device_stencil PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
    target_include_directories(jet2_xenos_gpu_device_stencil PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${FIXTURE_PACK}"
        "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
    target_link_libraries(jet2_xenos_gpu_device_stencil PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
    xsdk_add_xex(jet2_xenos_gpu_device_stencil NAME "Jet2 Xenos stencil gate")
    # Solo console fisica. Compilabili in CI, MA non invocare questi XEX in
    # Xenia: xsdk_present_open non rappresenta una vera uscita video.
    foreach(DISPLAY_PATH IN ITEMS native expanded)
        set(TARGET_NAME "jet2_xenos_hardware_display_${DISPLAY_PATH}")
        add_executable(${TARGET_NAME} EXCLUDE_FROM_ALL xenos_hardware_display_probe.cpp
            "../../../host/xbox360/gpu_xenos.cpp" "${FIXTURE_BUNDLE}" "${FIXTURE_LOOKUP}")
        set_target_properties(${TARGET_NAME} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
        target_compile_definitions(${TARGET_NAME} PRIVATE JET2_XENOS_DISPLAY)
        target_sources(${TARGET_NAME} PRIVATE xenos_present_native.c)
        if(DISPLAY_PATH STREQUAL "expanded")
            target_compile_definitions(${TARGET_NAME} PRIVATE JET2_XENOS_DISPLAY_SMOKE_EXPANDED)
        endif()
        target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
        target_include_directories(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${FIXTURE_PACK}"
            "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" "${V4X_ROOT}/third_party/vulkan-headers/include" "${V4X_ROOT}/include")
        target_link_libraries(${TARGET_NAME} PRIVATE "${V4X_ROOT}/build/libvulkan4xenon.a")
        xsdk_add_xex(${TARGET_NAME} NAME "Jet2 360 Display smoke ${DISPLAY_PATH}")
    endforeach()
endif()

# Scene sintetica usa moduli reali già inclusi nell'audit pubblico, non una
# seconda implementazione renderer; pack --include-present genera contract.
if(XENOS_SHADER_PACK_DIR AND XENOS_GPU_DEVICE_WIN32_INCLUDE
   AND EXISTS "${XENOS_SHADER_PACK_DIR}/jet2_scene_sources.h"
   AND EXISTS "${XENOS_SHADER_PACK_DIR}/jet2_scene_constants.h")
    include("${CMAKE_CURRENT_SOURCE_DIR}/gpu_runtime.cmake")
    get_filename_component(SCENE_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    foreach(PROFILE IN ITEMS correctness low medium busy)
        set(TARGET_NAME "jet2_xenos_scene_${PROFILE}")
        add_executable(${TARGET_NAME} EXCLUDE_FROM_ALL xenos_synthetic_scene_probe.cpp)
        set_target_properties(${TARGET_NAME} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
        if(PROFILE STREQUAL "low")
            target_compile_definitions(${TARGET_NAME} PRIVATE JET2_SCENE_PROFILE=0)
        elseif(PROFILE STREQUAL "medium")
            target_compile_definitions(${TARGET_NAME} PRIVATE JET2_SCENE_PROFILE=1)
        elseif(PROFILE STREQUAL "busy")
            target_compile_definitions(${TARGET_NAME} PRIVATE JET2_SCENE_PROFILE=2)
        endif()
        target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra -Werror -Wno-unused-parameter)
        target_include_directories(${TARGET_NAME} PRIVATE "${SCENE_REPO}/host")
        jet2_add_xenos_gpu_runtime(${TARGET_NAME} REPO "${SCENE_REPO}"
            SHADER_PACK "${XENOS_SHADER_PACK_DIR}" V4X "${V4X_ROOT}/build/libvulkan4xenon.a"
            V4X_ROOT "${V4X_ROOT}" WIN32_INCLUDE "${XENOS_GPU_DEVICE_WIN32_INCLUDE}" DISPLAY)
        xsdk_add_xex(${TARGET_NAME} NAME "Jet2 synthetic scene ${PROFILE}")
    endforeach()
endif()
