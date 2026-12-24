cmake_minimum_required(VERSION 3.20)
if (POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
project(leonida_nemesis LANGUAGES CXX RC)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(VICEHOOK_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../deps/vicehook/sdk/inc")
set(VICEHOOK_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../deps/vicehook/sdk/lib")
set(NEMESIS_CORE_INC "${CMAKE_CURRENT_SOURCE_DIR}/../nemesis_core/include")

add_library(nemesis_mod SHARED
    src/nemesis_mod.cpp
    src/nemesis_mod.rc
)
target_include_directories(nemesis_mod PRIVATE
    "${VICEHOOK_SDK_DIR}"
    "${NEMESIS_CORE_INC}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_directories(nemesis_mod PRIVATE "${VICEHOOK_LIB_DIR}")
target_link_libraries(nemesis_mod PRIVATE ViceHook)
target_compile_definitions(nemesis_mod PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
set_target_properties(nemesis_mod PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    OUTPUT_NAME "nemesis_mod"
)
if (MSVC)
    target_compile_options(nemesis_mod PRIVATE /W4 /EHsc /utf-8)
endif()
