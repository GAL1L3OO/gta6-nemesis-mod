cmake_minimum_required(VERSION 3.21)
project(NemesisMod LANGUAGES CXX RC)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/../deps/vicehook/sdk" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")
set(NEMESIS_CORE_INC "${CMAKE_SOURCE_DIR}/../nemesis_core/include" CACHE PATH "nemesis_core include folder")

add_library(nemesis_mod SHARED src/nemesis_mod.cpp src/nemesis_mod.rc)
set_target_properties(nemesis_mod PROPERTIES SUFFIX ".asi")
target_include_directories(nemesis_mod PRIVATE "${VICEHOOK_SDK}/inc" "${NEMESIS_CORE_INC}")
target_link_libraries(nemesis_mod PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
target_compile_definitions(nemesis_mod PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(nemesis_mod PRIVATE /W4 /utf-8)
