cmake_minimum_required(VERSION 3.20)
project(Crash-Team-Racing-Expanded C)
include(CheckCCompilerFlag)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "Crash Team Racing Expanded currently requires a 32-bit target. "
        "Select Win32 for MSVC, an i686 MinGW compiler on Windows, or pass -m32 "
        "in the initial compiler and linker flags on Linux."
    )
endif()

set(CRASH_TEAM_RACING_EXPANDED_MSVC_FRONTEND OFF)
if(CMAKE_C_COMPILER_ID STREQUAL "MSVC" OR CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
    set(CRASH_TEAM_RACING_EXPANDED_MSVC_FRONTEND ON)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE NEVER)

include("${CMAKE_CURRENT_LIST_DIR}/cmake/CtrNativeVersion.cmake")
message(STATUS "Crash Team Racing Expanded ${CRASH_TEAM_RACING_EXPANDED_VERSION} (version source: ${CRASH_TEAM_RACING_EXPANDED_VERSION_SOURCE})")

function(ctr_native_add_label_warning_if_supported target warning flag_check)
    set(saved_required_flags "${CMAKE_REQUIRED_FLAGS}")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        set(CMAKE_REQUIRED_FLAGS "${CMAKE_REQUIRED_FLAGS} -Werror=unknown-warning-option")
    endif()

    check_c_compiler_flag("${warning}" "${flag_check}")
    set(CMAKE_REQUIRED_FLAGS "${saved_required_flags}")

    if(${flag_check})
        target_compile_options(${target} PRIVATE "${warning}")
    endif()
endfunction()

# The warning set every first-party target is held to, so a test and the code it
# covers report the same diagnostics.
function(ctr_native_apply_common_options target)
    if(CRASH_TEAM_RACING_EXPANDED_MSVC_FRONTEND)
        target_compile_options(${target} PRIVATE
            /W4
            /bigobj
            /arch:SSE2
            /wd4152
            /wd4244
            /wd4245
            /wd4310
            /wd5287
        )
    else()
        target_compile_options(${target} PRIVATE
            -msse2
            -Wenum-conversion
            -Wenum-compare
            -Wswitch-enum
            -Wformat
            -Wparentheses
            $<$<CONFIG:Release>:-O2>
            $<$<CONFIG:Release>:-g>
        )

        if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wstrict-aliasing=2)
            ctr_native_add_label_warning_if_supported(${target} -Wfree-labels CTR_HAS_WFREE_LABELS)
        elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
            ctr_native_add_label_warning_if_supported(${target} -Wc23-extensions CTR_HAS_WC23_EXTENSIONS)
        endif()
    endif()
endfunction()

# SDL3
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG ON CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
set(SDL_POWER OFF CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
set(SDL_OPENGLES OFF CACHE BOOL "" FORCE)
set(SDL_OFFSCREEN OFF CACHE BOOL "" FORCE)
set(SDL_SNDIO OFF CACHE BOOL "" FORCE)
set(SDL_SNDIO_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
add_subdirectory(externals/SDL)

# Keep the vendored parser in its own translation unit, separate from main.c's
# game/platform unity build. The source revision and license are recorded there.
add_library(tomlc17 STATIC externals/tomlc17/tomlc17.c)
set_target_properties(tomlc17 PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(tomlc17 PUBLIC "${CMAKE_SOURCE_DIR}/externals/tomlc17")

add_library(ctr_native_io STATIC platform/native_ini.c platform/native_external_file.c)
set_target_properties(ctr_native_io PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(ctr_native_io PUBLIC "${CMAKE_SOURCE_DIR}/include")
target_link_libraries(ctr_native_io PUBLIC SDL3::SDL3)
ctr_native_apply_common_options(ctr_native_io)
if(CRASH_TEAM_RACING_EXPANDED_MSVC_FRONTEND)
    target_compile_definitions(ctr_native_io PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Crash Team Racing Expanded
add_executable(crash_team_racing_expanded
    main.c
    game/HOWL/howl_unity.c
    game/UI/ui_unity.c
    game/Vehicle/vehicle_unity.c
    game/230.c
    game/231/race_unity.c
    game/232/hub_unity.c
    game/233/cutscene_unity.c
    platform/config/native_config_ini.c
    platform/config/native_config.c
    platform/config/native_camera_preferences.c
    platform/config/native_profile.c
    platform/config/native_controls.c
    platform/native_glad.c
    platform/native_build_info.c
)
if(WIN32)
    enable_language(RC)
    # SDL uses the first icon group in the executable for the window class.
    target_sources(crash_team_racing_expanded PRIVATE resources/ctr-expanded.rc)
    set_source_files_properties(resources/ctr-expanded.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/ctr-expanded.ico")
else()
    configure_file(resources/ctr-expanded.png resources/ctr-expanded.png COPYONLY)
endif()
file(GLOB_RECURSE CTR_SHIPPED_TEXT_CATALOGS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/resources/text/*/expanded.toml"
    "${CMAKE_SOURCE_DIR}/resources/text/*/retail.toml"
    "${CMAKE_SOURCE_DIR}/resources/text/*/language.toml")
set_property(TARGET crash_team_racing_expanded APPEND PROPERTY LINK_DEPENDS ${CTR_SHIPPED_TEXT_CATALOGS} "${CMAKE_SOURCE_DIR}/cmake/CopyTextCatalogs.cmake")
add_custom_command(TARGET crash_team_racing_expanded POST_BUILD
    COMMAND ${CMAKE_COMMAND} "-DSOURCE=${CMAKE_SOURCE_DIR}" "-DDESTINATION=$<TARGET_FILE_DIR:crash_team_racing_expanded>"
            -P "${CMAKE_SOURCE_DIR}/cmake/CopyTextCatalogs.cmake"
    VERBATIM
)
# Keep managed catalogs current on ordinary builds even when the executable did
# not need relinking (notably with multi-configuration generators).
add_custom_target(ctr_text_catalogs ALL
    COMMAND ${CMAKE_COMMAND} "-DSOURCE=${CMAKE_SOURCE_DIR}" "-DDESTINATION=$<TARGET_FILE_DIR:crash_team_racing_expanded>"
            -P "${CMAKE_SOURCE_DIR}/cmake/CopyTextCatalogs.cmake"
    VERBATIM
)
add_custom_target(ctr_presets ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:crash_team_racing_expanded>/resources/presets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_SOURCE_DIR}/resources/presets/vanilla.ini"
            "${CMAKE_SOURCE_DIR}/resources/presets/expanded.ini"
            "$<TARGET_FILE_DIR:crash_team_racing_expanded>/resources/presets"
    VERBATIM
)
add_dependencies(crash_team_racing_expanded ctr_presets)
set_target_properties(crash_team_racing_expanded PROPERTIES
    C_STANDARD 17
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
target_include_directories(crash_team_racing_expanded PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_compile_definitions(crash_team_racing_expanded PRIVATE
    CTR_INTERNAL
    _CRT_SECURE_NO_WARNINGS
)
# Only native_build_info.c includes this generated header, so version changes
# do not recompile the resident core or menu unity groups.
configure_file(cmake/ctr_build_info.h.in generated/ctr_build_info.h @ONLY)

# Memory and BSP-leaf telemetry. Off unless asked for: it samples per frame and
# writes to the log, which is wanted while measuring a configuration and not
# wanted in a build that only has to run. Enable with
# -DCTR_DIAGNOSTICS=ON.
option(CTR_DIAGNOSTICS "Compile the memory and BSP-leaf diagnostics" OFF)
if(CTR_DIAGNOSTICS)
    target_compile_definitions(crash_team_racing_expanded PRIVATE CTR_DIAGNOSTICS)
endif()
#TODO(aalhendi): fix warnings
ctr_native_apply_common_options(crash_team_racing_expanded)
target_link_libraries(crash_team_racing_expanded SDL3::SDL3 tomlc17 ctr_native_io)
include("${CMAKE_CURRENT_LIST_DIR}/cmake/CtrNativeTrackTools.cmake")
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_link_options(crash_team_racing_expanded PRIVATE -static-libgcc)
endif()
if(MINGW)
    target_link_options(crash_team_racing_expanded PRIVATE -static)
endif()

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
