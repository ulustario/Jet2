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
