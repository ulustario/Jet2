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

# Prova con mixer, DSP, spatial e primitive reali del port CPU.
# JET2_CPU_ROOT può essere la stessa checkout integrata o il checkpoint CPU.
option(JET2_BUILD_FRAME_PROBE "Build real software mixer Frame XEX" OFF)
set(JET2_CPU_ROOT "" CACHE PATH "Jet2 checkout with native CPU runtime")
if(JET2_BUILD_FRAME_PROBE)
    get_filename_component(JET2_AUDIO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    if(NOT EXISTS "${JET2_CPU_ROOT}/host/xbox360/sys_runtime.cpp")
        message(FATAL_ERROR "JET2_CPU_ROOT must have the native CPU runtime")
    endif()
    set(frame_runtime
        "${JET2_AUDIO_ROOT}/host/sound.cpp"
        "${JET2_AUDIO_ROOT}/host/dsp56300.cpp"
        "${JET2_AUDIO_ROOT}/host/spatial.cpp"
        "${JET2_AUDIO_ROOT}/host/xbox360/sys_audio.cpp"
        "${JET2_CPU_ROOT}/host/posix/kernel.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/sys_runtime.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/sys_paths.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/memory_services.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/memory_query_native.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/memory_abi.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/wide_ownership.cpp")
    foreach(probe IN ITEMS mixer_frame mixer_shutdown)
        add_executable(jet2_${probe}_probe ${probe}_probe.cpp ${frame_runtime})
        target_compile_features(jet2_${probe}_probe PRIVATE cxx_std_20)
        target_compile_definitions(jet2_${probe}_probe PRIVATE
            JET2_XBOX360_TARGET=1 JET2_AUDIO_HOST_TEST=1 __stdcall= __cdecl=)
        target_compile_options(jet2_${probe}_probe PRIVATE -ffunction-sections -fdata-sections)
        target_include_directories(jet2_${probe}_probe PRIVATE
            "${JET2_CPU_ROOT}/host/posix" "${JET2_CPU_ROOT}/host" "${JET2_AUDIO_ROOT}/host/posix")
        target_link_options(jet2_${probe}_probe PRIVATE -Wl,--gc-sections)
        target_link_libraries(jet2_${probe}_probe PRIVATE SDL3::SDL3-static)
        xsdk_add_xex(jet2_${probe}_probe)
    endforeach()
endif()

# File target vero del checkpoint CPU storage. Il probe non richiede
# risorse del gioco e deve essere un titolo separato (env data/save proprie).
option(JET2_BUILD_AUDIO_STORAGE_PROBE "Build real audio header/storage/settings XEX" OFF)
if(JET2_BUILD_AUDIO_STORAGE_PROBE)
    get_filename_component(JET2_AUDIO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    if(NOT EXISTS "${JET2_CPU_ROOT}/host/xbox360/storage_route.hpp")
        message(FATAL_ERROR "JET2_CPU_ROOT must have target storage bridge")
    endif()
    add_executable(jet2_audio_storage_probe
        audio_storage_probe.cpp
        "${JET2_AUDIO_ROOT}/host/sound.cpp"
        "${JET2_AUDIO_ROOT}/host/dsp56300.cpp"
        "${JET2_AUDIO_ROOT}/host/spatial.cpp"
        "${JET2_AUDIO_ROOT}/host/xbox360/sound_settings.cpp"
        "${JET2_CPU_ROOT}/host/files.cpp"
        "${JET2_CPU_ROOT}/host/posix/kernel.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/sys_runtime.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/sys_paths.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/memory_services.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/memory_query_native.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/memory_abi.cpp"
        "${JET2_CPU_ROOT}/host/xbox360/wide_ownership.cpp")
    target_compile_features(jet2_audio_storage_probe PRIVATE cxx_std_20)
    target_compile_definitions(jet2_audio_storage_probe PRIVATE
        JET2_XBOX360_TARGET=1 __stdcall= __cdecl=)
    target_compile_options(jet2_audio_storage_probe PRIVATE -ffunction-sections -fdata-sections)
    target_include_directories(jet2_audio_storage_probe PRIVATE
        "${JET2_CPU_ROOT}/host/posix" "${JET2_CPU_ROOT}/host" "${JET2_AUDIO_ROOT}/host/posix")
    target_link_options(jet2_audio_storage_probe PRIVATE -Wl,--gc-sections)
    target_link_libraries(jet2_audio_storage_probe PRIVATE SDL3::SDL3-static)
    xsdk_add_xex(jet2_audio_storage_probe)
endif()
