cmake_minimum_required(VERSION 3.25)
project(jet2_audio_probe C CXX)

if(NOT XSDK)
    message(FATAL_ERROR "Use xsdk/cmake/xsdk.cmake and the PowerPC toolchain")
endif()
# SDL3_DIR deve indicare l'installazione statica SDL-xenon con lo stesso SDK.
find_package(SDL3 REQUIRED CONFIG NO_CMAKE_FIND_ROOT_PATH)
add_executable(jet2_audio_probe audio_probe.cpp)
target_compile_features(jet2_audio_probe PRIVATE cxx_std_17)
target_compile_options(jet2_audio_probe PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(jet2_audio_probe PRIVATE JET2_XBOX360_TARGET)
target_link_libraries(jet2_audio_probe PRIVATE SDL3::SDL3-static)
xsdk_add_xex(jet2_audio_probe)

# Prova indipendente dal driver audio; nessuna libreria SDL nel link.
add_executable(jet2_pad_probe pad_probe.cpp)
target_compile_features(jet2_pad_probe PRIVATE cxx_std_17)
target_compile_options(jet2_pad_probe PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(jet2_pad_probe PRIVATE JET2_XBOX360_TARGET)
xsdk_add_xex(jet2_pad_probe)
