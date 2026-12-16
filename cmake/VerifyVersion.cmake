cmake_minimum_required(VERSION 3.20)

# Run from the repository root with cmake [-DBINARY=...] -P cmake/VerifyVersion.cmake.
if(NOT DEFINED BINARY)
    set(BINARY "build/crash_team_racing_expanded")
    if(CMAKE_HOST_WIN32)
        string(APPEND BINARY ".exe")
    endif()
endif()

include("${CMAKE_CURRENT_LIST_DIR}/CtrNativeVersion.cmake")
if(NOT CRASH_TEAM_RACING_EXPANDED_VERSION OR CRASH_TEAM_RACING_EXPANDED_VERSION STREQUAL "0.0.0-dev")
    message(FATAL_ERROR "No release version resolved. Check that the checkout includes tags and history.")
endif()

get_filename_component(BINARY "${BINARY}" ABSOLUTE)
if(NOT EXISTS "${BINARY}")
    message(FATAL_ERROR "Missing executable: ${BINARY}")
endif()
execute_process(
    COMMAND "${BINARY}" --version
    RESULT_VARIABLE result
    OUTPUT_VARIABLE reported
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "${BINARY} --version failed: ${result}")
endif()

set(expected "Crash Team Racing Expanded ${CRASH_TEAM_RACING_EXPANDED_VERSION} (${CRASH_TEAM_RACING_EXPANDED_BUILD_ID})")
if(NOT reported STREQUAL expected)
    message(FATAL_ERROR "Expected: ${expected}\nReported: ${reported}")
endif()
message(STATUS "Version matches: ${reported}")
