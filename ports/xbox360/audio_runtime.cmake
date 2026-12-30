# Moduli audio/input nativi del primo target Xbox 360 locale.
# Includere una sola volta nel target host o bootstrap; NON insieme a
# host/pads.cpp, host/input.cpp, host/music.cpp o sys_posix AskSoundDevice.
function(jet2_add_audio_runtime target audio_root)
    cmake_parse_arguments(AUDIO "EXTERNAL_SETTINGS" "" "" ${ARGN})
    if(NOT TARGET SDL3::SDL3-static)
        message(FATAL_ERROR "Audio target richiede SDL-xenon statico")
    endif()
    target_sources(${target} PRIVATE
        "${audio_root}/host/sound.cpp"
        "${audio_root}/host/dsp56300.cpp"
        "${audio_root}/host/spatial.cpp"
        "${audio_root}/host/xbox360/sys_audio.cpp"
        "${audio_root}/host/xbox360/pads.cpp"
        "${audio_root}/host/xbox360/input.cpp"
        "${audio_root}/host/xbox360/music_local.cpp")
    if(NOT AUDIO_EXTERNAL_SETTINGS)
        target_sources(${target} PRIVATE "${audio_root}/host/xbox360/sound_settings.cpp")
    endif()
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_definitions(${target} PRIVATE JET2_XBOX360_TARGET=1)
    target_link_libraries(${target} PRIVATE SDL3::SDL3-static)
endfunction()
