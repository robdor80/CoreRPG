cmake_minimum_required(VERSION 3.25)
project(CoreRPGDynamicUniverseBenchmark LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "This benchmark requires Windows x64 and MSVC")
endif()
set(CORERPG_SOURCE "" CACHE PATH "Clean CoreRPG checkout to benchmark")
set(CORE_EXPECTED_SHA "" CACHE STRING "Exact Git revision being benchmarked")
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CORERPG_SOURCE}" rev-parse HEAD
    OUTPUT_VARIABLE core_sha OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CORERPG_SOURCE}" status --porcelain
    OUTPUT_VARIABLE core_status OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(NOT core_sha STREQUAL CORE_EXPECTED_SHA OR core_status)
    message(FATAL_ERROR "The CoreRPG checkout must be clean and match CORE_EXPECTED_SHA")
endif()

set(source_manifest "")
foreach(name IN ITEMS CMakeLists.txt benchmark.cpp build.py run.py)
    file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/${name}" checksum)
    string(APPEND source_manifest "${name} ${checksum}\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${name}")
endforeach()
string(SHA256 source_sha "${source_manifest}")

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(CORERPG_BUILD_CONTENT_JSON OFF CACHE BOOL "" FORCE)
add_subdirectory("${CORERPG_SOURCE}" core)
add_executable(ud_bench benchmark.cpp)
target_compile_features(ud_bench PRIVATE cxx_std_20)
target_compile_options(ud_bench PRIVATE /W4 /permissive- /utf-8)
target_compile_definitions(ud_bench PRIVATE
    "BENCH_SOURCE_SHA=\"${source_sha}\""
    "BENCH_CORE_SHA=\"${core_sha}\""
    "BENCH_COMPILER_VERSION=\"${CMAKE_CXX_COMPILER_VERSION}\"")
target_link_libraries(ud_bench PRIVATE CoreRPG::CoreRPG Psapi)
