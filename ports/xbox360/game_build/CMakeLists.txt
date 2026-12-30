cmake_minimum_required(VERSION 3.25)
project(jet2_xbox360_game_core CXX)
set(JET2_PREPARED "" CACHE PATH "Directory prodotta da prepare_game.py")
option(JET2_CORE_HOST "Compila solo i test host delle unità reali" OFF)
if(NOT EXISTS "${JET2_PREPARED}/manifest.json")
  message(FATAL_ERROR "Preparare i sorgenti con prepare_game.py --output")
endif()
if(NOT JET2_CORE_HOST AND NOT COMMAND xsdk_add_xex)
  message(FATAL_ERROR "Usare la toolchain xsdk, non quella desktop")
endif()
set(SOURCE "${JET2_PREPARED}/src")
include("${JET2_PREPARED}/core_sources.cmake")
add_library(jet2_game_core STATIC ${JET2_CORE_SOURCES} guid.cpp)
target_include_directories(jet2_game_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/include" "${JET2_PREPARED}/compat" "${JET2_PREPARED}/compat/jet2_legacy"
  "${SOURCE}/JSRF/Core" "${SOURCE}/JSRF/Mission"
  "${SOURCE}/JSRF/Hud" "${SOURCE}/JSRF/Sound" "${SOURCE}/JSRF/Stage")
set_target_properties(jet2_game_core PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
# Il costruttore inline originale viene chiamato da altre unità: deve essere emesso.
target_compile_options(jet2_game_core PRIVATE -include xtl_calling.hpp -fkeep-inline-functions -ffunction-sections -fdata-sections -Wno-write-strings -ffp-contract=off -fno-strict-aliasing)
add_executable(jet2_360_game_core_test test_game_core.cpp test_graph.cpp test_regions.cpp test_abi.cpp native_log.cpp)
target_link_libraries(jet2_360_game_core_test PRIVATE jet2_game_core)
# Gli header D3D/DSound includono metodi inline che chiamano i backend.
# GC delle sezioni non referenziate, senza fornire fake implementazioni.
target_link_options(jet2_360_game_core_test PRIVATE -Wl,--gc-sections)
set_target_properties(jet2_360_game_core_test PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
if(JET2_CORE_HOST)
  target_compile_definitions(jet2_360_game_core_test PRIVATE JET2_CORE_HOST)
  enable_testing()
  add_test(NAME jet2_game_core COMMAND jet2_360_game_core_test)
else()
  target_compile_definitions(jet2_game_core PUBLIC JET2_XBOX360_TARGET)
  xsdk_add_xex(jet2_360_game_core_test NAME "Jet2 360 game core")
endif()
