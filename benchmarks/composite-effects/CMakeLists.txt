cmake_minimum_required(VERSION 3.25)
project(CoreRPGCompositeBenchmark LANGUAGES CXX)

add_subdirectory(../typed-state typed-state)
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CORERPG_SOURCE}" rev-parse HEAD
    OUTPUT_VARIABLE core_sha OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)

add_executable(composite_bench benchmark.cpp)
target_compile_features(composite_bench PRIVATE cxx_std_20)
target_compile_definitions(composite_bench PRIVATE COMPOSITE_CORE_SHA="${core_sha}")
target_compile_options(composite_bench PRIVATE /W4 /permissive-)
target_link_libraries(composite_bench PRIVATE CoreRPG::CoreRPG Psapi)
