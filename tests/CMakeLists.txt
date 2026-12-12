# GENESIS test targets.

function(add_genesis_test name)
    add_executable(${name} ${ARGN})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/support)
    target_link_libraries(${name} PRIVATE genesis)
    genesis_apply_strict_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_genesis_test(genesis-unit-math unit/math_test.cpp)
add_genesis_test(genesis-unit-units unit/units_test.cpp)
add_genesis_test(genesis-unit-config unit/config_test.cpp)
add_genesis_test(genesis-unit-force unit/force_test.cpp)
add_genesis_test(genesis-unit-diagnostics unit/diagnostics_test.cpp)
add_genesis_test(genesis-unit-json unit/json_test.cpp)
add_genesis_test(genesis-unit-checksum unit/checksum_test.cpp)

add_genesis_test(genesis-numerical-orbit numerical/orbit_test.cpp)
add_genesis_test(genesis-numerical-convergence numerical/convergence_test.cpp)
add_genesis_test(genesis-numerical-properties numerical/property_test.cpp)

add_genesis_test(genesis-integration-roundtrip integration/roundtrip_test.cpp)

add_genesis_test(genesis-integration-cli integration/cli_test.cpp)
target_compile_definitions(genesis-integration-cli
    PRIVATE GENESIS_CLI_PATH="$<TARGET_FILE:genesis-cli>")
