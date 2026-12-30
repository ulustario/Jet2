# Servizi reali Xbox 360: libreria separata dalle TU legacy XTL, che hanno
# header Win32 e definizioni HANDLE differenti. Non collegare host/log.cpp,
# host/crt.cpp, host/posix/memory.cpp, host/posix/sys_posix.cpp, host/specs.cpp.
function(jet2_add_native_services target)
    cmake_parse_arguments(NS "HOST_ABI_AUDIT" "REPO;XSDK_HEADERS" "" ${ARGN})
    if(NOT NS_REPO OR NOT IS_DIRECTORY "${NS_REPO}/host/xbox360")
        message(FATAL_ERROR "jet2_add_native_services richiede REPO root completo")
    endif()
    if(TARGET ${target})
        message(FATAL_ERROR "Target native services duplicato: ${target}")
    endif()
    if(NOT NS_HOST_ABI_AUDIT AND (NOT COMMAND xsdk_add_xex OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4))
        message(FATAL_ERROR "Native services richiedono toolchain xsdk PPC32")
    endif()
    set(root "${NS_REPO}/host")
    add_library(${target} STATIC
        "${root}/posix/kernel.cpp"
        "${root}/xbox360/sys_runtime.cpp"
        "${root}/xbox360/sys_paths.cpp"
        "${root}/xbox360/memory_abi.cpp"
        "${root}/xbox360/memory_services.cpp"
        "${root}/xbox360/memory_query_native.cpp"
        "${root}/xbox360/game_heap.cpp"
        "${root}/xbox360/wide_ownership.cpp"
        "${root}/xbox360/native_diagnostics.cpp"
        "${root}/xbox360/save_file_io.cpp"
        "${root}/files.cpp"
        "${root}/xapi_names.cpp"
        "${root}/threads.cpp"
        "${root}/watch.cpp")
    target_include_directories(${target} PRIVATE "${root}/posix" "${root}")
    target_compile_definitions(${target} PRIVATE JET2_XBOX360_TARGET=1 "__stdcall=" "__cdecl=" "__fastcall=")
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections -fno-strict-aliasing)
    if(NS_HOST_ABI_AUDIT)
        # Solo audit Linux LP64: fornire un path che esponga xsdk/kernel.h
        # senza gli header POSIX del target, che sostituirebbero quelli Linux.
        if(NOT EXISTS "${NS_XSDK_HEADERS}/xsdk/kernel.h")
            message(FATAL_ERROR "HOST_ABI_AUDIT richiede XSDK_HEADERS separati")
        endif()
        target_include_directories(${target} SYSTEM PRIVATE "${NS_XSDK_HEADERS}")
        target_compile_definitions(${target} PRIVATE JET2_DIAGNOSTICS_HOST_TEST=1)
    endif()
endfunction()
