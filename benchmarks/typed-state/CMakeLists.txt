cmake_minimum_required(VERSION 3.25)
project(CoreRPGTypedStateBenchmark LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "This benchmark requires MSVC x64")
endif()
set(CORERPG_SOURCE "" CACHE PATH "Clean CoreRPG checkout with I2")
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CORERPG_SOURCE}" rev-parse HEAD
    OUTPUT_VARIABLE core_sha OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CORERPG_SOURCE}" status --porcelain
    OUTPUT_VARIABLE core_status OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
if(core_status)
    message(FATAL_ERROR "I2 benchmark requires a clean CoreRPG checkout")
endif()

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(CORERPG_BUILD_CONTENT_JSON OFF CACHE BOOL "" FORCE)
add_subdirectory("${CORERPG_SOURCE}" core)
add_executable(typed_bench benchmark.cpp)
target_compile_features(typed_bench PRIVATE cxx_std_20)
target_compile_definitions(typed_bench PRIVATE I2_CORE_SHA="${core_sha}")
target_compile_options(typed_bench PRIVATE /W4 /permissive-)
target_link_libraries(typed_bench PRIVATE CoreRPG::CoreRPG Psapi)
