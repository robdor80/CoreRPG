cmake_minimum_required(VERSION 3.25)

project(
    CoreRPG
    VERSION 0.1.0
    DESCRIPTION "Portable, engine-agnostic RPG simulation core"
    LANGUAGES CXX
)

if(CMAKE_CONFIGURATION_TYPES AND DEFINED CMAKE_BUILD_TYPE)
    message(VERBOSE "CMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE} is only used by single-config generators")
endif()

include(CTest)

option(
    CORERPG_BUILD_CONTENT_JSON
    "Build the optional CoreRPG JSON content integration library"
    OFF
)

add_library(CoreRPG STATIC)
add_library(CoreRPG::CoreRPG ALIAS CoreRPG)

target_sources(
    CoreRPG
    PRIVATE
        src/timeline.cpp
        src/agenda.cpp
        src/activity.cpp
        src/logistics.cpp
    src/initiative_wire.cpp
    src/initiative_plan.cpp
    src/initiative_campaign.cpp
    src/adaptation_campaign.cpp
    src/bond_wire.cpp
    src/bond_campaign.cpp
        src/organization.cpp
        src/continuity.cpp
        src/autonomy.cpp
        src/autonomy_campaign.cpp
        src/psychology.cpp
        src/memory.cpp
        src/physiology.cpp
        src/social.cpp
        src/social_view.cpp
        src/psychology_campaign.cpp
        src/psychology_persistence.cpp
        src/commitment.cpp
        src/temporal.cpp
        src/development.cpp
        src/demography_catalog.cpp
        src/demography_checkpoint.cpp
        src/demography_budget.cpp
        src/demography_balance.cpp
        src/demography_view.cpp
        src/demography_stage.cpp
        src/demography_process.cpp
        src/demography_birth.cpp
        src/agenda_persistence.cpp
        src/typed_schema.cpp
        src/typed_state.cpp
        src/composite_effects.cpp
        src/typed_persistence.cpp
        src/history.cpp
        src/campaign_persistence.cpp
        src/action.cpp
        src/content_compatibility.cpp
        src/content_catalog.cpp
        src/content_diagnostic.cpp
        src/content_id.cpp
        src/procedural.cpp
        src/procedural_origin.cpp
        src/procedural_admission.cpp
        src/entity_structure.cpp
        src/inspector.cpp
        src/knowledge.cpp
        src/visibility.cpp
        src/context_builder.cpp
        src/population.cpp
        src/semantic_version.cpp
        src/simulation.cpp
        src/version_requirement.cpp
        src/random.cpp
        src/random_streams.cpp
        src/persistence.cpp
        src/rule_check.cpp
        src/resource_kind.cpp
        src/roll_action.cpp
        src/version.cpp
        src/world_state.cpp
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES
            include/corerpg/timeline.hpp
            include/corerpg/autonomy.hpp
            include/corerpg/typed_schema.hpp
            include/corerpg/typed_state.hpp
            include/corerpg/history.hpp
            include/corerpg/campaign_persistence.hpp
            include/corerpg/psychology.hpp
            include/corerpg/organization.hpp
            include/corerpg/memory.hpp
            include/corerpg/physiology.hpp
            include/corerpg/social.hpp
            include/corerpg/action.hpp
            include/corerpg/content_compatibility.hpp
            include/corerpg/content_catalog.hpp
            include/corerpg/content_definition_input.hpp
            include/corerpg/content_diagnostic.hpp
            include/corerpg/content_manifest.hpp
            include/corerpg/content_pack_input.hpp
            include/corerpg/definition_reference.hpp
            include/corerpg/definition_id.hpp
            include/corerpg/entity_id.hpp
            include/corerpg/entity_structure.hpp
            include/corerpg/inspector.hpp
            include/corerpg/knowledge.hpp
            include/corerpg/visibility.hpp
            include/corerpg/context_builder.hpp
            include/corerpg/pack_dependency.hpp
            include/corerpg/pack_id.hpp
            include/corerpg/procedural.hpp
            include/corerpg/persistence_limits.hpp
            include/corerpg/persistence.hpp
            include/corerpg/random.hpp
            include/corerpg/random_streams.hpp
            include/corerpg/rule_check.hpp
            include/corerpg/resource_definition.hpp
            include/corerpg/resource_kind.hpp
            include/corerpg/roll_action.hpp
            include/corerpg/semantic_version.hpp
            include/corerpg/simulation.hpp
            include/corerpg/version.hpp
            include/corerpg/version_requirement.hpp
            include/corerpg/world_state.hpp
)

target_compile_features(CoreRPG PUBLIC cxx_std_20)

set_target_properties(
    CoreRPG
    PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED YES
        CXX_EXTENSIONS NO
)

target_include_directories(
    CoreRPG
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_definitions(
    CoreRPG
    PRIVATE CORERPG_VERSION_STRING="${PROJECT_VERSION}"
)

if(MSVC)
    target_compile_options(CoreRPG PRIVATE /W4 /permissive-)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(CoreRPG PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CORERPG_BUILD_CONTENT_JSON)
    include(FetchContent)

    set(JSONCONS_BUILD_TESTS OFF CACHE BOOL "Build the jsoncons test suite" FORCE)

    FetchContent_Declare(
        jsoncons
        SYSTEM
        GIT_REPOSITORY https://github.com/danielaparker/jsoncons.git
        # jsoncons v1.9.0
        GIT_TAG bcb44594c50c495ee1e690602cdd71455942ad0e
        GIT_PROGRESS TRUE
    )

    FetchContent_MakeAvailable(jsoncons)

    set(content_schema_directory "${PROJECT_SOURCE_DIR}/schemas/content/0.1.0")
    set(content_schema_generated_directory
        "${CMAKE_CURRENT_BINARY_DIR}/generated/corerpg/content_json"
    )
    set(content_schema_generated_header
        "${content_schema_generated_directory}/embedded_content_schemas.hpp"
    )

    add_custom_command(
        OUTPUT "${content_schema_generated_header}"
        COMMAND
            "${CMAKE_COMMAND}"
            "-DOUTPUT_FILE=${content_schema_generated_header}"
            "-DTYPES_SCHEMA=${content_schema_directory}/types.schema.json"
            "-DMANIFEST_SCHEMA=${content_schema_directory}/content-pack-manifest.schema.json"
            "-DRESOURCE_SCHEMA=${content_schema_directory}/resource-definition.schema.json"
            -P "${PROJECT_SOURCE_DIR}/cmake/embed_content_schemas.cmake"
        DEPENDS
            cmake/embed_content_schemas.cmake
            schemas/content/0.1.0/types.schema.json
            schemas/content/0.1.0/content-pack-manifest.schema.json
            schemas/content/0.1.0/resource-definition.schema.json
        COMMENT "Embedding Content Contract 0.1.0 JSON schemas"
        VERBATIM
    )

    add_library(CoreRPGContentJson STATIC)
    add_library(CoreRPG::ContentJson ALIAS CoreRPGContentJson)

    target_sources(
        CoreRPGContentJson
        PRIVATE
            "${content_schema_generated_header}"
            src/content_catalog_loader.cpp
            src/content_json_backend.cpp
            src/content_json_document_decoder.cpp
            src/content_json_document_internal.hpp
            src/content_json_schema_validator.cpp
            src/content_pack_loader.cpp
        PUBLIC
            FILE_SET HEADERS
            BASE_DIRS include
            FILES
                include/corerpg/content_json/content_catalog_loader.hpp
                include/corerpg/content_json/content_document_decoder.hpp
                include/corerpg/content_json/json_document_reader.hpp
                include/corerpg/content_json/json_schema_validator.hpp
                include/corerpg/content_json/content_pack_loader.hpp
    )

    target_compile_features(CoreRPGContentJson PUBLIC cxx_std_20)

    set_target_properties(
        CoreRPGContentJson
        PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED YES
            CXX_EXTENSIONS NO
    )

    target_link_libraries(
        CoreRPGContentJson
        PUBLIC
            CoreRPG::CoreRPG
        PRIVATE
            jsoncons
    )

    target_include_directories(
        CoreRPGContentJson
        PRIVATE
            "${CMAKE_CURRENT_BINARY_DIR}/generated"
        PUBLIC
            $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
    )

    if(MSVC)
        target_compile_options(CoreRPGContentJson PRIVATE /W4 /permissive-)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(CoreRPGContentJson PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

option(CORERPG_BUILD_PSYCHOLOGY_BENCHMARK "Expose the standalone headless psychology bank target" OFF)
if(CORERPG_BUILD_PSYCHOLOGY_BENCHMARK OR (BUILD_TESTING AND CMAKE_SYSTEM_NAME STREQUAL "Linux"))
    add_executable(corerpg_psychology_benchmark EXCLUDE_FROM_ALL benchmarks/psychology/benchmark.cpp)
    target_link_libraries(corerpg_psychology_benchmark PRIVATE CoreRPG::CoreRPG)
    target_compile_features(corerpg_psychology_benchmark PRIVATE cxx_std_20)
    target_compile_definitions(corerpg_psychology_benchmark PRIVATE CORERPG_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    set_target_properties(corerpg_psychology_benchmark PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    if(WIN32)
        target_link_libraries(corerpg_psychology_benchmark PRIVATE Psapi)
    endif()
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
