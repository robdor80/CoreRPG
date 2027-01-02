include(FetchContent)

set(BUILD_GMOCK OFF)
set(INSTALL_GTEST OFF)
set(gtest_force_shared_crt ON)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG b514bdc898e2951020cbdca1304b75f5950d1f59
    GIT_PROGRESS TRUE
)

FetchContent_MakeAvailable(googletest)

add_executable(
    corerpg_tests
    timeline_test.cpp
    agenda_test.cpp
    agenda_i2_test.cpp
    agenda_i3_test.cpp
    agenda_i4_test.cpp
    typed_schema_test.cpp
    typed_state_test.cpp
    composite_effects_test.cpp
    typed_save_budget_test.cpp
    history_test.cpp
    action_test.cpp
    action_persistence_test.cpp
    action_determinism_test.cpp
    content_compatibility_test.cpp
    content_catalog_test.cpp
    content_pack_validation_test.cpp
    content_manifest_test.cpp
    content_id_test.cpp
    procedural_test.cpp
    procedural_admission_test.cpp
    procedural_reserves_test.cpp
    procedural_composition_test.cpp
    procedural_preview_test.cpp
    entity_structure_test.cpp
    external_content_restore_test.cpp
    inspector_diagnostic_test.cpp
    inspector_integration_test.cpp
    inspector_test.cpp
    knowledge_test.cpp
    knowledge_persistence_test.cpp
    visibility_test.cpp
    context_builder_test.cpp
    context_security_test.cpp
    population_test.cpp
    population_persistence_test.cpp
    persistence_test.cpp
    random_test.cpp
    random_streams_test.cpp
    rule_check_test.cpp
    roll_action_test.cpp
    smoke_test.cpp
    simulation_test.cpp
    world_state_integration_test.cpp
    world_state_test.cpp
)

target_link_libraries(
    corerpg_tests
    PRIVATE
        CoreRPG::CoreRPG
        GTest::gtest_main
)

set_target_properties(
    corerpg_tests
    PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
)

if(MSVC)
    target_compile_options(corerpg_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_compile_definitions(corerpg_tests PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

include(GoogleTest)
gtest_discover_tests(corerpg_tests)

add_executable(corerpg_history_process history_process.cpp)
target_link_libraries(corerpg_history_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_history_process PRIVATE cxx_std_20)
foreach(fault RANGE 0 6)
    # Each configure gets a fresh isolated destination; existing saves are never deleted.
    string(TIMESTAMP history_run "%Y%m%d%H%M%S")
    set(history_path "${CMAKE_CURRENT_BINARY_DIR}/history-process-${history_run}-${fault}")
    add_test(NAME HistoryProcess.write_${fault} COMMAND corerpg_history_process write "${history_path}" ${fault})
    set_tests_properties(HistoryProcess.write_${fault} PROPERTIES FIXTURES_SETUP history_${fault})
    add_test(NAME HistoryProcess.read_${fault} COMMAND corerpg_history_process read "${history_path}" ${fault})
    set_tests_properties(HistoryProcess.read_${fault} PROPERTIES FIXTURES_REQUIRED history_${fault})
endforeach()

add_executable(corerpg_timeline_allocation_tests timeline_allocation_test.cpp)
target_link_libraries(corerpg_timeline_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_timeline_allocation_tests PRIVATE cxx_std_20)
gtest_discover_tests(corerpg_timeline_allocation_tests)

add_executable(corerpg_typed_schema_allocation_tests typed_schema_allocation_test.cpp)
target_link_libraries(corerpg_typed_schema_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_typed_schema_allocation_tests PRIVATE cxx_std_20)
set_target_properties(corerpg_typed_schema_allocation_tests PROPERTIES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_typed_schema_allocation_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(corerpg_typed_schema_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_typed_schema_allocation_tests)

add_executable(corerpg_typed_state_process typed_state_process.cpp)
target_link_libraries(corerpg_typed_state_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_typed_state_process PRIVATE cxx_std_20)
set_target_properties(corerpg_typed_state_process PROPERTIES CXX_EXTENSIONS NO)
set(typed_archive "${CMAKE_CURRENT_BINARY_DIR}/typed-state-v4-process.bin")
add_test(NAME TypedStateProcess.write COMMAND corerpg_typed_state_process write "${typed_archive}")
set_tests_properties(TypedStateProcess.write PROPERTIES FIXTURES_SETUP typed_archive)
add_test(NAME TypedStateProcess.read COMMAND corerpg_typed_state_process read "${typed_archive}")
set_tests_properties(TypedStateProcess.read PROPERTIES FIXTURES_REQUIRED typed_archive)

add_executable(corerpg_procedural_admission_process procedural_admission_process.cpp)
target_link_libraries(corerpg_procedural_admission_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_procedural_admission_process PRIVATE cxx_std_20)
set_target_properties(corerpg_procedural_admission_process PROPERTIES CXX_EXTENSIONS NO)
set(admission_archive "${CMAKE_CURRENT_BINARY_DIR}/procedural-admission-v5-process.bin")
add_test(NAME ProceduralAdmissionProcess.write COMMAND corerpg_procedural_admission_process write "${admission_archive}")
set_tests_properties(ProceduralAdmissionProcess.write PROPERTIES FIXTURES_SETUP admission_archive)
add_test(NAME ProceduralAdmissionProcess.read COMMAND corerpg_procedural_admission_process read "${admission_archive}")
set_tests_properties(ProceduralAdmissionProcess.read PROPERTIES FIXTURES_REQUIRED admission_archive)

add_executable(corerpg_procedural_reserves_process procedural_reserves_process.cpp)
target_link_libraries(corerpg_procedural_reserves_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_procedural_reserves_process PRIVATE cxx_std_20)
set_target_properties(corerpg_procedural_reserves_process PROPERTIES CXX_EXTENSIONS NO)
set(reserves_archive "${CMAKE_CURRENT_BINARY_DIR}/procedural-reserves-v5-process.bin")
add_test(NAME ProceduralReservesProcess.write COMMAND corerpg_procedural_reserves_process write "${reserves_archive}")
set_tests_properties(ProceduralReservesProcess.write PROPERTIES FIXTURES_SETUP reserves_archive)
add_test(NAME ProceduralReservesProcess.read COMMAND corerpg_procedural_reserves_process read "${reserves_archive}")
set_tests_properties(ProceduralReservesProcess.read PROPERTIES FIXTURES_REQUIRED reserves_archive)

add_executable(corerpg_procedural_composition_process procedural_composition_process.cpp)
target_link_libraries(corerpg_procedural_composition_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_procedural_composition_process PRIVATE cxx_std_20)
set_target_properties(corerpg_procedural_composition_process PROPERTIES CXX_EXTENSIONS NO)
set(composition_archive "${CMAKE_CURRENT_BINARY_DIR}/procedural-composition-prefix.bin")
add_test(NAME ProceduralCompositionProcess.write COMMAND corerpg_procedural_composition_process write "${composition_archive}")
set_tests_properties(ProceduralCompositionProcess.write PROPERTIES FIXTURES_SETUP composition_archive)
add_test(NAME ProceduralCompositionProcess.read COMMAND corerpg_procedural_composition_process read "${composition_archive}")
set_tests_properties(ProceduralCompositionProcess.read PROPERTIES FIXTURES_REQUIRED composition_archive)

add_executable(corerpg_procedural_universes_process procedural_universes_process.cpp)
target_link_libraries(corerpg_procedural_universes_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_procedural_universes_process PRIVATE cxx_std_20)
set_target_properties(corerpg_procedural_universes_process PROPERTIES CXX_EXTENSIONS NO)
foreach(profile IN ITEMS station village industry)
    set(archive "${CMAKE_CURRENT_BINARY_DIR}/procedural-${profile}.bin")
    add_test(NAME ProceduralUniverses.${profile}.write
        COMMAND corerpg_procedural_universes_process write fixture.${profile} "${archive}")
    add_test(NAME ProceduralUniverses.${profile}.read
        COMMAND corerpg_procedural_universes_process read fixture.${profile} "${archive}")
    set_tests_properties(ProceduralUniverses.${profile}.write PROPERTIES FIXTURES_SETUP universe_${profile})
    set_tests_properties(ProceduralUniverses.${profile}.read PROPERTIES FIXTURES_REQUIRED universe_${profile})
endforeach()

# Compile the cross-platform P19 driver in the normal test matrix.
add_executable(corerpg_admission_benchmark ../benchmarks/procedural-admission/benchmark.cpp)
target_link_libraries(corerpg_admission_benchmark PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_admission_benchmark PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_admission_benchmark PRIVATE cxx_std_20)
target_compile_definitions(corerpg_admission_benchmark PRIVATE CORERPG_BENCH_I3 CORERPG_BENCH_I4)
set_target_properties(corerpg_admission_benchmark PROPERTIES CXX_EXTENSIONS NO)
if(WIN32)
    target_link_libraries(corerpg_admission_benchmark PRIVATE Psapi)
endif()

add_executable(corerpg_composite_process composite_process.cpp)
target_link_libraries(corerpg_composite_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_composite_process PRIVATE cxx_std_20)
set_target_properties(corerpg_composite_process PROPERTIES CXX_EXTENSIONS NO)
foreach(domain IN ITEMS energy repair)
    set(archive "${CMAKE_CURRENT_BINARY_DIR}/composite-${domain}.bin")
    add_test(NAME CompositeProcess.${domain}.write COMMAND corerpg_composite_process write "${domain}" "${archive}")
    set_tests_properties(CompositeProcess.${domain}.write PROPERTIES FIXTURES_SETUP composite_${domain})
    add_test(NAME CompositeProcess.${domain}.read COMMAND corerpg_composite_process read "${domain}" "${archive}")
    set_tests_properties(CompositeProcess.${domain}.read PROPERTIES FIXTURES_REQUIRED composite_${domain})
endforeach()

# Keep allocation failure instrumentation isolated from all other test executables.
add_executable(corerpg_world_state_allocation_tests world_state_allocation_test.cpp)
target_link_libraries(
    corerpg_world_state_allocation_tests
    PRIVATE CoreRPG::CoreRPG GTest::gtest_main
)
set_target_properties(
    corerpg_world_state_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
)
if(MSVC)
    target_compile_options(corerpg_world_state_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_world_state_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_world_state_allocation_tests)

# Persistence failures exercise every staged allocation without instrumenting other suites.
add_executable(corerpg_persistence_allocation_tests persistence_allocation_test.cpp)
target_link_libraries(corerpg_persistence_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
set_target_properties(corerpg_persistence_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_persistence_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_persistence_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_persistence_allocation_tests)

add_executable(corerpg_entity_structure_allocation_tests entity_structure_allocation_test.cpp)
target_link_libraries(corerpg_entity_structure_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
set_target_properties(corerpg_entity_structure_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_entity_structure_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_entity_structure_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_entity_structure_allocation_tests)

# Action/step allocation failures must not instrument any other test executable.
add_executable(corerpg_action_allocation_tests action_allocation_test.cpp)
target_link_libraries(corerpg_action_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
set_target_properties(corerpg_action_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_action_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_action_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
# CI MSVC: observed discovery-only 5 s timeout in run 52421189463.
# Give only this Windows enumeration more startup slack; test execution limits unchanged.
if(MSVC)
    gtest_discover_tests(corerpg_action_allocation_tests DISCOVERY_TIMEOUT 30)
else()
    gtest_discover_tests(corerpg_action_allocation_tests)
endif()

add_executable(corerpg_knowledge_allocation_tests knowledge_allocation_test.cpp)
target_link_libraries(corerpg_knowledge_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
set_target_properties(corerpg_knowledge_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_knowledge_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_knowledge_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_knowledge_allocation_tests)

if(CORERPG_BUILD_CONTENT_JSON)
    add_executable(
        corerpg_content_json_tests
        content_catalog_loader_test.cpp
        content_json_document_decoder_test.cpp
        content_json_document_reader_test.cpp
        content_json_schema_validator_test.cpp
        content_pack_loader_test.cpp
    )

    target_link_libraries(
        corerpg_content_json_tests
        PRIVATE
            CoreRPG::ContentJson
            GTest::gtest_main
    )

    target_compile_definitions(
        corerpg_content_json_tests
        PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    )

    set_target_properties(
        corerpg_content_json_tests
        PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO
    )

    if(MSVC)
        target_compile_options(corerpg_content_json_tests PRIVATE /W4 /permissive-)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(corerpg_content_json_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    gtest_discover_tests(corerpg_content_json_tests)
endif()

# Isolate Inspector allocation injection; ordinary queries must never allocate.
add_executable(corerpg_inspector_allocation_tests inspector_allocation_test.cpp)
target_link_libraries(corerpg_inspector_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
set_target_properties(corerpg_inspector_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_inspector_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_inspector_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_inspector_allocation_tests)

# Compile and execute the neutral Host example in every existing CI configuration.
add_executable(corerpg_context_host_example ../examples/authorized_context_host.cpp)
target_link_libraries(corerpg_context_host_example PRIVATE CoreRPG::CoreRPG)
set_target_properties(corerpg_context_host_example
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
add_test(NAME ContextHostExample COMMAND corerpg_context_host_example)

# Isolated global allocation instrumentation for the entire authorized pipeline.
add_executable(corerpg_context_allocation_tests context_allocation_test.cpp)
target_link_libraries(corerpg_context_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
set_target_properties(corerpg_context_allocation_tests
    PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_context_allocation_tests PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(corerpg_context_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_context_allocation_tests)

# Optional, offline cross-repository test. Production libraries never fetch a game.
set(CORERPG_NIMROEL_SOURCE_DIR "" CACHE PATH "Pinned Nimroel checkout for 4.13 integration tests")
if(CORERPG_NIMROEL_SOURCE_DIR)
    if(NOT CORERPG_BUILD_CONTENT_JSON)
        message(FATAL_ERROR "Nimroel integration requires the optional ContentJson target")
    endif()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    get_filename_component(CORERPG_NIMROEL_SOURCE_DIR "${CORERPG_NIMROEL_SOURCE_DIR}"
        ABSOLUTE BASE_DIR "${PROJECT_SOURCE_DIR}")
    file(TO_CMAKE_PATH "${CORERPG_NIMROEL_SOURCE_DIR}" CORERPG_NIMROEL_SOURCE_DIR)
    set(nimroel_pack "${CORERPG_NIMROEL_SOURCE_DIR}/ContentPacks/treskal-villages/pack")
    set(nimroel_validator "${CORERPG_NIMROEL_SOURCE_DIR}/Tools/CoreRPG413/validate.py")
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${nimroel_validator}"
        --core-root "${PROJECT_SOURCE_DIR}" --source-root "${CORERPG_NIMROEL_SOURCE_DIR}"
        --pack "${nimroel_pack}" RESULT_VARIABLE nimroel_validation)
    if(NOT nimroel_validation EQUAL 0)
        message(FATAL_ERROR "Nimroel source/release preflight failed")
    endif()
    add_test(NAME NimroelReleasePreflight COMMAND "${Python3_EXECUTABLE}" "${nimroel_validator}"
        --core-root "${PROJECT_SOURCE_DIR}" --source-root "${CORERPG_NIMROEL_SOURCE_DIR}"
        --pack "${nimroel_pack}")
    set_tests_properties(NimroelReleasePreflight PROPERTIES FIXTURES_SETUP nimroel_release)
    add_executable(corerpg_nimroel_integration_tests nimroel_content_pack_test.cpp)
    target_link_libraries(corerpg_nimroel_integration_tests
        PRIVATE CoreRPG::ContentJson GTest::gtest_main jsoncons)
    target_compile_features(corerpg_nimroel_integration_tests PRIVATE cxx_std_20)
    target_compile_definitions(corerpg_nimroel_integration_tests
        PRIVATE CORERPG_NIMROEL_PACK_DIR="${nimroel_pack}")
    if(MSVC)
        target_compile_options(corerpg_nimroel_integration_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(corerpg_nimroel_integration_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    gtest_discover_tests(corerpg_nimroel_integration_tests PROPERTIES FIXTURES_REQUIRED nimroel_release)
endif()

# Isolate allocation failure injection for the pure procedural contracts.
add_executable(corerpg_procedural_allocation_tests procedural_allocation_test.cpp)
target_link_libraries(corerpg_procedural_allocation_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_procedural_allocation_tests PRIVATE cxx_std_20)
set_target_properties(corerpg_procedural_allocation_tests PROPERTIES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(corerpg_procedural_allocation_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(corerpg_procedural_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
gtest_discover_tests(corerpg_procedural_allocation_tests)

add_executable(corerpg_agenda_process agenda_process.cpp)
target_link_libraries(corerpg_agenda_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_agenda_process PRIVATE cxx_std_20)
foreach(mode legacy typed legacy-i2 typed-i2 legacy-i3 typed-i3 legacy-i4)
    set(checkpoint "${CMAKE_CURRENT_BINARY_DIR}/agenda-${mode}.bin")
    add_test(NAME AgendaProcess.${mode}.write COMMAND corerpg_agenda_process write "${mode}" "${checkpoint}")
    set_tests_properties(AgendaProcess.${mode}.write PROPERTIES FIXTURES_SETUP agenda_${mode})
    add_test(NAME AgendaProcess.${mode}.read COMMAND corerpg_agenda_process read "${mode}" "${checkpoint}")
    set_tests_properties(AgendaProcess.${mode}.read PROPERTIES FIXTURES_REQUIRED agenda_${mode})
endforeach()

add_executable(corerpg_agenda_benchmark ../benchmarks/dynamic-universe/agenda_i1.cpp)
target_link_libraries(corerpg_agenda_benchmark PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_agenda_benchmark PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_agenda_benchmark PRIVATE cxx_std_20)

add_executable(corerpg_commitment_benchmark ../benchmarks/dynamic-universe/agenda_i4.cpp)
target_link_libraries(corerpg_commitment_benchmark PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_commitment_benchmark PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_commitment_benchmark PRIVATE cxx_std_20)

add_executable(corerpg_psychology_tests psychology_test.cpp)
target_link_libraries(corerpg_psychology_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_psychology_tests PRIVATE cxx_std_20)
target_compile_definitions(corerpg_psychology_tests PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
gtest_discover_tests(corerpg_psychology_tests TEST_PREFIX "Psychology.")
add_executable(corerpg_psychology_process psychology_process.cpp)
target_link_libraries(corerpg_psychology_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_psychology_process PRIVATE cxx_std_20)
target_compile_definitions(corerpg_psychology_process PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
foreach(mode write read)
    add_test(NAME Psychology.P06.Process_${mode} COMMAND corerpg_psychology_process ${mode} "${CMAKE_CURRENT_BINARY_DIR}/psychology-${history_run}.bin")
endforeach()
set_tests_properties(Psychology.P06.Process_write PROPERTIES FIXTURES_SETUP psychology)
set_tests_properties(Psychology.P06.Process_read PROPERTIES FIXTURES_REQUIRED psychology)
add_executable(corerpg_psychology_allocation psychology_allocation.cpp)
target_link_libraries(corerpg_psychology_allocation PRIVATE CoreRPG::CoreRPG)
if(WIN32)
    target_link_libraries(corerpg_psychology_allocation PRIVATE dbghelp)
endif()
target_compile_features(corerpg_psychology_allocation PRIVATE cxx_std_20)
target_compile_definitions(corerpg_psychology_allocation PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME Psychology.P05.Allocation COMMAND corerpg_psychology_allocation)

add_executable(corerpg_memory_tests memory_test.cpp)
target_link_libraries(corerpg_memory_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_memory_tests PRIVATE cxx_std_20)
target_compile_definitions(corerpg_memory_tests PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
gtest_discover_tests(corerpg_memory_tests TEST_PREFIX "Memory.")
foreach(mode write read)
    add_test(NAME Memory.P12.Process_${mode} COMMAND corerpg_psychology_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/memory-${history_run}.bin" memory)
endforeach()
set_tests_properties(Memory.P12.Process_write PROPERTIES FIXTURES_SETUP memory)
set_tests_properties(Memory.P12.Process_read PROPERTIES FIXTURES_REQUIRED memory)
add_test(NAME Memory.P12.Allocation COMMAND corerpg_psychology_allocation memory)
foreach(mode write read)
    add_test(NAME Memory.P10.Proposition_process_${mode} COMMAND corerpg_psychology_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/proposition-${history_run}.bin" proposition)
endforeach()
set_tests_properties(Memory.P10.Proposition_process_write PROPERTIES FIXTURES_SETUP proposition)
set_tests_properties(Memory.P10.Proposition_process_read PROPERTIES FIXTURES_REQUIRED proposition)

add_executable(corerpg_social_tests social_test.cpp)
target_link_libraries(corerpg_social_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_social_tests PRIVATE cxx_std_20)
target_compile_definitions(corerpg_social_tests PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
gtest_discover_tests(corerpg_social_tests TEST_PREFIX "Social.")
add_executable(corerpg_social_process social_process.cpp)
target_link_libraries(corerpg_social_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_social_process PRIVATE cxx_std_20)
target_compile_definitions(corerpg_social_process PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
foreach(mode write read)
    add_test(NAME Social.P17.Counterfactual_${mode} COMMAND corerpg_social_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/social-${history_run}.bin")
endforeach()
set_tests_properties(Social.P17.Counterfactual_write PROPERTIES FIXTURES_SETUP social)
set_tests_properties(Social.P17.Counterfactual_read PROPERTIES FIXTURES_REQUIRED social)
add_test(NAME Social.P18.Allocation COMMAND corerpg_psychology_allocation social)

add_executable(corerpg_physiology_tests physiology_test.cpp activity_test.cpp organization_test.cpp continuity_test.cpp production_test.cpp logistics_test.cpp)
target_link_libraries(corerpg_physiology_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_compile_features(corerpg_physiology_tests PRIVATE cxx_std_20)
target_compile_definitions(corerpg_physiology_tests PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
gtest_discover_tests(corerpg_physiology_tests TEST_PREFIX "Physiology." PROPERTIES TIMEOUT 180)
add_executable(corerpg_logistics_receipt_process logistics_receipt_process.cpp)
target_link_libraries(corerpg_logistics_receipt_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_logistics_receipt_process PRIVATE cxx_std_20)
target_compile_definitions(corerpg_logistics_receipt_process PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
foreach(mode write read)
    add_test(NAME LogisticsReceiptProcess.${mode} COMMAND corerpg_logistics_receipt_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/logistics-rejected-receipt.bin")
endforeach()
set_tests_properties(LogisticsReceiptProcess.write PROPERTIES FIXTURES_SETUP logistics_receipt)
set_tests_properties(LogisticsReceiptProcess.read PROPERTIES FIXTURES_REQUIRED logistics_receipt)
add_test(NAME Physiology.P23.Allocation COMMAND corerpg_psychology_allocation body)
set_tests_properties(Physiology.P23.Allocation PROPERTIES TIMEOUT 180)
foreach(mode write read)
    add_test(NAME Physiology.P23.Counterfactual_${mode} COMMAND corerpg_social_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/body-${history_run}.bin" body)
endforeach()
set_tests_properties(Physiology.P23.Counterfactual_write PROPERTIES FIXTURES_SETUP physiology)
set_tests_properties(Physiology.P23.Counterfactual_read PROPERTIES FIXTURES_REQUIRED physiology)

add_test(NAME Autonomy.Allocation COMMAND corerpg_psychology_allocation autonomy)
foreach(mode write read)
    add_test(NAME Autonomy.Counterfactual_${mode} COMMAND corerpg_social_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/autonomy-${history_run}.bin" autonomy)
endforeach()
set_tests_properties(Autonomy.Counterfactual_write PROPERTIES FIXTURES_SETUP autonomy_io)
set_tests_properties(Autonomy.Counterfactual_read PROPERTIES FIXTURES_REQUIRED autonomy_io)

add_test(NAME Activity.Allocation COMMAND corerpg_psychology_allocation activity)
foreach(mode write read)
    add_test(NAME Activity.Process_${mode} COMMAND corerpg_social_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/activity-${history_run}.bin" activity)
endforeach()
set_tests_properties(Activity.Process_write PROPERTIES FIXTURES_SETUP activity_io)
set_tests_properties(Activity.Process_read PROPERTIES FIXTURES_REQUIRED activity_io)

add_test(NAME Organization.Allocation COMMAND corerpg_psychology_allocation organization)
foreach(mode write read)
    add_test(NAME Organization.Process_${mode} COMMAND corerpg_social_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/organization-${history_run}.bin" organization)
endforeach()
set_tests_properties(Organization.Process_write PROPERTIES FIXTURES_SETUP organization_io)
set_tests_properties(Organization.Process_read PROPERTIES FIXTURES_REQUIRED organization_io)

add_test(NAME OrganizationContinuity.Allocation COMMAND corerpg_psychology_allocation continuity)
foreach(mode write read)
    add_test(NAME OrganizationContinuity.Process_${mode} COMMAND corerpg_social_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/continuity-${history_run}.bin" continuity)
endforeach()
set_tests_properties(OrganizationContinuity.Process_write PROPERTIES FIXTURES_SETUP continuity_io)
set_tests_properties(OrganizationContinuity.Process_read PROPERTIES FIXTURES_REQUIRED continuity_io)

add_executable(corerpg_initiative_wire_tests initiative_wire_test.cpp initiative_persistence_test.cpp adaptation_test.cpp recovery_test.cpp bond_test.cpp)
target_link_libraries(corerpg_initiative_wire_tests PRIVATE CoreRPG::CoreRPG GTest::gtest_main)
target_include_directories(corerpg_initiative_wire_tests PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(corerpg_initiative_wire_tests PRIVATE cxx_std_20)
target_compile_definitions(corerpg_initiative_wire_tests PRIVATE
    CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    CORERPG_I6_WIRE_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/initiative/wire-v1.txt")
gtest_discover_tests(corerpg_initiative_wire_tests)

# Focal UD-03.07 lifecycle contract, reusing the isolated TIME19 fixture.
add_executable(corerpg_lifecycle_fences time19/lifecycle.cpp)
target_link_libraries(corerpg_lifecycle_fences PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_lifecycle_fences PRIVATE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_lifecycle_fences PRIVATE cxx_std_20)
target_compile_definitions(corerpg_lifecycle_fences PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME Time19.LifecycleFences COMMAND corerpg_lifecycle_fences)
add_executable(corerpg_core_vital time19/core_vital.cpp)
target_link_libraries(corerpg_core_vital PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_core_vital PRIVATE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_core_vital PRIVATE cxx_std_20)
target_compile_definitions(corerpg_core_vital PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set(core_vital_dir "${CMAKE_CURRENT_BINARY_DIR}/core-vital")
add_test(NAME Time19.CoreVitalSource COMMAND corerpg_core_vital "${core_vital_dir}")
set_tests_properties(Time19.CoreVitalSource PROPERTIES FIXTURES_SETUP core_vital_image)
add_test(NAME Time20.IndependentVitalRecovery COMMAND corerpg_core_vital --recover-independent "${core_vital_dir}")
set_tests_properties(Time20.IndependentVitalRecovery PROPERTIES FIXTURES_REQUIRED core_vital_image)

add_executable(corerpg_initiative_process initiative_process.cpp)
target_link_libraries(corerpg_initiative_process PRIVATE CoreRPG::CoreRPG)
target_compile_features(corerpg_initiative_process PRIVATE cxx_std_20)
target_compile_definitions(corerpg_initiative_process PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set(initiative_process_dir "${CMAKE_CURRENT_BINARY_DIR}/initiative-process")
add_test(NAME InitiativeProcess.write COMMAND corerpg_initiative_process write "${initiative_process_dir}")
add_test(NAME InitiativeProcess.read COMMAND corerpg_initiative_process read "${initiative_process_dir}")
set_tests_properties(InitiativeProcess.write PROPERTIES FIXTURES_SETUP initiative_image)
set_tests_properties(InitiativeProcess.read PROPERTIES FIXTURES_REQUIRED initiative_image)

add_test(NAME InitiativeAllocation.PreparationAndRestore COMMAND corerpg_psychology_allocation initiative)
add_test(NAME AdaptationAllocation.FenceAndReassignment COMMAND corerpg_psychology_allocation adaptation)

add_executable(corerpg_recovery_process recovery_process.cpp)
target_link_libraries(corerpg_recovery_process PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_recovery_process PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_features(corerpg_recovery_process PRIVATE cxx_std_20)
target_compile_definitions(corerpg_recovery_process PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
foreach(mode write read)
    add_test(NAME RecoveryProcess.${mode} COMMAND corerpg_recovery_process ${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/recovery-process")
endforeach()
set_tests_properties(RecoveryProcess.write PROPERTIES FIXTURES_SETUP recovery_image)
set_tests_properties(RecoveryProcess.read PROPERTIES FIXTURES_REQUIRED recovery_image)
add_test(NAME RecoveryAllocation.RestoreCreditAndAck COMMAND corerpg_psychology_allocation recovery)

foreach(mode IN ITEMS write read)
    add_test(NAME Time19Process.${mode} COMMAND corerpg_recovery_process bond-${mode}
        "${CMAKE_CURRENT_BINARY_DIR}/time19-process")
endforeach()
set_tests_properties(Time19Process.write PROPERTIES FIXTURES_SETUP bonded_image)
set_tests_properties(Time19Process.read PROPERTIES FIXTURES_REQUIRED bonded_image)

foreach(scenario IN ITEMS history revocation)
    foreach(mode IN ITEMS write read)
        add_test(NAME Time19AuthorityProcess.${scenario}_${mode}
            COMMAND corerpg_recovery_process authority-${scenario}-${mode}
                "${CMAKE_CURRENT_BINARY_DIR}/time19-authority-process")
    endforeach()
    set_tests_properties(Time19AuthorityProcess.${scenario}_write
        PROPERTIES FIXTURES_SETUP bonded_${scenario}_image)
    set_tests_properties(Time19AuthorityProcess.${scenario}_read
        PROPERTIES FIXTURES_REQUIRED bonded_${scenario}_image)
endforeach()

find_package(Python3 3.10 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME Time19.CoreVitalOracle COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/time19/core_vital_oracle.py" "${core_vital_dir}")
    set_tests_properties(Time19.CoreVitalOracle PROPERTIES FIXTURES_REQUIRED core_vital_image)
    add_test(NAME P42.Viability COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/p42_viability_test.py" -v)
endif()

add_executable(corerpg_development time19/development.cpp)
target_link_libraries(corerpg_development PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_development PRIVATE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_development PRIVATE cxx_std_20)
target_compile_definitions(corerpg_development PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME Time20.DevelopmentRuntime COMMAND corerpg_development)
set(development_dir "${CMAKE_CURRENT_BINARY_DIR}/development-custody")
add_test(NAME Time22.DevelopmentWrite COMMAND corerpg_development write "${development_dir}")
set_tests_properties(Time22.DevelopmentWrite PROPERTIES FIXTURES_SETUP development_image)
add_test(NAME Time22.DevelopmentRecovery COMMAND corerpg_development read "${development_dir}")
set_tests_properties(Time22.DevelopmentRecovery PROPERTIES FIXTURES_REQUIRED development_image)
if(Python3_Interpreter_FOUND)
    add_test(NAME Time22.DevelopmentOracle COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/time19/development_oracle.py" "${development_dir}")
    set_tests_properties(Time22.DevelopmentOracle PROPERTIES FIXTURES_REQUIRED development_image)
endif()

add_executable(corerpg_demography_contracts demography/contracts.cpp)
target_link_libraries(corerpg_demography_contracts PRIVATE CoreRPG::CoreRPG)
target_include_directories(corerpg_demography_contracts PRIVATE "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(corerpg_demography_contracts PRIVATE cxx_std_20)
target_compile_definitions(corerpg_demography_contracts PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
add_test(NAME Demography.PrivateContracts COMMAND corerpg_demography_contracts)
if(Python3_Interpreter_FOUND)
    add_test(NAME Demography.CatalogOracle COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/demography/catalog_oracle.py" --check)
endif()
if(Python3_Interpreter_FOUND)
    add_test(NAME Demography.SizingOracle COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/demography/sizing_oracle.py")
endif()
add_test(NAME Demography.CountPages COMMAND corerpg_demography_contracts count-pages)
if(Python3_Interpreter_FOUND)
    add_test(NAME Demography.CohortCuts COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/demography/cohort_cut_oracle.py" --run $<TARGET_FILE:corerpg_demography_contracts>)
    add_test(NAME Demography.PageOracle COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/demography/page_oracle.py" --check)
else()
    add_test(NAME Demography.CohortCuts COMMAND corerpg_demography_contracts cohort-cuts)
endif()
add_test(NAME Demography.WriterCuts COMMAND corerpg_demography_contracts writers)
if(Python3_Interpreter_FOUND)
    add_test(NAME Demography.SeedVectors COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/demography/dmp_seed_oracle.py" $<TARGET_FILE:corerpg_demography_contracts>)
    add_test(NAME Demography.WriterOracle COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/demography/writer_oracle.py" $<TARGET_FILE:corerpg_demography_contracts>)
    add_test(NAME Demography.SealCheckpoint COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/demography/checkpoint_oracle.py" $<TARGET_FILE:corerpg_demography_contracts>)
    add_test(NAME Demography.SealPages COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/demography/checkpoint_oracle.py" $<TARGET_FILE:corerpg_demography_contracts> --pages)
endif()
