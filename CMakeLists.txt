cmake_minimum_required(VERSION 3.25)

project(genesis
    VERSION 0.1.0
    DESCRIPTION "GENESIS scientific computing platform, gravity module"
    LANGUAGES CXX)

# IC23 section 12.2: required language mode.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build configuration" FORCE)
endif()

# IC23 section 12.3: release builds enable link time optimization. The
# setting makes a plain configuration without a preset produce the same
# release link as the documented release preset.
get_property(GENESIS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT GENESIS_MULTI_CONFIG AND CMAKE_BUILD_TYPE STREQUAL "Release")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT GENESIS_IPO_SUPPORTED)
    if(GENESIS_IPO_SUPPORTED)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(Sanitizers)

# Build identity recorded in experiment provenance (GENESIS section 14.2).
execute_process(
    COMMAND git rev-parse --verify HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE GENESIS_GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE GENESIS_GIT_RESULT
    ERROR_QUIET)
if(GENESIS_GIT_RESULT EQUAL 0)
    set(GENESIS_GIT_COMMIT_VALUE "${GENESIS_GIT_COMMIT}")
else()
    set(GENESIS_GIT_COMMIT_VALUE "unknown")
endif()

set(GENESIS_PROVENANCE_DEFINITIONS
    GENESIS_COMPILER_ID="${CMAKE_CXX_COMPILER_ID}"
    GENESIS_COMPILER_VERSION="${CMAKE_CXX_COMPILER_VERSION}"
    GENESIS_OPERATING_SYSTEM="${CMAKE_SYSTEM_NAME}"
    GENESIS_TARGET_PROCESSOR="${CMAKE_SYSTEM_PROCESSOR}"
    GENESIS_GIT_COMMIT="${GENESIS_GIT_COMMIT_VALUE}")

add_library(genesis STATIC
    src/core/log.cpp
    src/core/version.cpp
    src/units/units.cpp
    src/data/checksum.cpp
    src/data/config.cpp
    src/data/json_writer.cpp
    src/data/json_reader.cpp
    src/data/output.cpp
    src/data/text_utilities.cpp
    src/experiment/runner.cpp
    src/numerical/integrators.cpp
    src/physics/gravity/model.cpp
    src/physics/gravity/force.cpp
    src/physics/gravity/diagnostics.cpp)
target_include_directories(genesis
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_definitions(genesis
    PRIVATE
        ${GENESIS_PROVENANCE_DEFINITIONS}
        GENESIS_BUILD_TYPE="$<CONFIG>")
genesis_apply_strict_warnings(genesis)

add_executable(genesis-cli apps/genesis-cli/main.cpp)
target_link_libraries(genesis-cli PRIVATE genesis)
genesis_apply_strict_warnings(genesis-cli)

enable_testing()
add_subdirectory(tests)
