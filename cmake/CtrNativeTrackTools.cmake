# Only the game target needs the external patch decoder.
if(WIN32)
    set(decoder_platform windows)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
    set(decoder_platform linux)
endif()
if(decoder_platform)
    add_custom_target(ctr_track_tools
        COMMAND "${CMAKE_COMMAND}" "-DPLATFORM=${decoder_platform}" "-DCACHE_DIR=${CMAKE_BINARY_DIR}/_deps/track-tools"
            -P "${CMAKE_SOURCE_DIR}/cmake/Xdelta.cmake"
        COMMENT "Verifying xdelta3 (download if missing)"
        VERBATIM
    )
    add_dependencies(crash_team_racing_expanded ctr_track_tools)
endif()
