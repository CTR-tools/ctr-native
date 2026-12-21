# Test suites.
#
# Each suite is its own executable so a failure names the suite that failed and
# so CLion can run one without starting the game.
set(CTR_TEST_OUTPUT_DIR "${CMAKE_BINARY_DIR}/tests")
set(CTR_TEST_SUITES "")

add_library(ctr_test_game_globals STATIC shared/ctr_test_game_globals.c)
target_include_directories(ctr_test_game_globals PRIVATE ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR})
set_target_properties(ctr_test_game_globals PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
ctr_native_apply_common_options(ctr_test_game_globals)

add_test(NAME crash_team_racing_expanded_version COMMAND $<TARGET_FILE:crash_team_racing_expanded> --version)
set_tests_properties(crash_team_racing_expanded_version PROPERTIES PASS_REGULAR_EXPRESSION "^Crash Team Racing Expanded ")

# Declares one suite. NAME is both the target and the CTest name. SOURCES are
# the files it compiles.
function(ctr_add_test_suite NAME)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBRARIES" ${ARGN})
    add_executable(${NAME} ${ARG_SOURCES})
    target_link_libraries(${NAME} PRIVATE ctr_test_game_globals ctr_native_io)

    set_target_properties(${NAME} PROPERTIES
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
        RUNTIME_OUTPUT_DIRECTORY "${CTR_TEST_OUTPUT_DIR}"
    )

    # shared/ for the harness, the repository root so a suite can name
    # platform/ and game/ sources by path, and include/ for project headers.
    target_include_directories(${NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/include
    )

    ctr_native_apply_common_options(${NAME})

    if(CRASH_TEAM_RACING_EXPANDED_MSVC_FRONTEND)
        # main.c sets this for the game tree because it compiles the same platform
        # sources; a suite does too.
        target_compile_definitions(${NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
        # A suite asserts on compile-time constants on purpose: a timeout window,
        # a default, a version bump. /W4 reports every one of those as C4127.
        target_compile_options(${NAME} PRIVATE /wd4127)
    endif()

    if(ARG_LIBRARIES)
        target_link_libraries(${NAME} PRIVATE ${ARG_LIBRARIES})
    endif()
    if(MINGW)
        target_link_options(${NAME} PRIVATE -static)
    endif()

    add_test(NAME ${NAME} COMMAND ${NAME})
    # The suites resolve their own scratch directories rather than reading and
    # writing the working directory, but pinning it keeps CLion and ctest
    # starting them from the same place regardless.
    set_tests_properties(${NAME} PROPERTIES WORKING_DIRECTORY "${CTR_TEST_OUTPUT_DIR}")

    set(CTR_TEST_SUITES ${CTR_TEST_SUITES} ${NAME} PARENT_SCOPE)
endfunction()

ctr_add_test_suite(test_overlay_runtime SOURCES test_overlay_runtime.c)
ctr_add_test_suite(test_checkpoint_slots SOURCES test_checkpoint_slots.c)

ctr_add_test_suite(test_build_info
    SOURCES build-info/test_build_info.c ${CMAKE_SOURCE_DIR}/platform/native_build_info.c
)
target_include_directories(test_build_info PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/build-info)

# Header-only, so it needs none of the platform unit.
ctr_add_test_suite(test_carousel SOURCES menu-helpers/test_carousel.c)
ctr_add_test_suite(test_rectmenu SOURCES menu-helpers/test_rectmenu.c)
ctr_add_test_suite(test_ghost_tape SOURCES test_ghost_tape.c)
ctr_add_test_suite(test_ui_map SOURCES test_ui_map.c)
ctr_add_test_suite(test_particle_renderer SOURCES particle_renderer_smoke.c ${CMAKE_SOURCE_DIR}/platform/native_gpu_links.c)
ctr_add_test_suite(test_song_pool SOURCES test_song_pool.c)
ctr_add_test_suite(test_gte_gpl_shift SOURCES gte_gpl_shift_regression.c)
ctr_add_test_suite(test_vs_quip SOURCES hud/test_vs_quip.c)
ctr_add_test_suite(test_matrix_to_rot SOURCES test_matrix_to_rot.c)
ctr_add_test_suite(test_memcard_helpers SOURCES test_memcard_helpers.c)
ctr_add_test_suite(test_character_select_grid SOURCES character-select/test_character_select_grid.c)
ctr_add_test_suite(test_character_select_list SOURCES character-select/test_character_select_list.c)
ctr_add_test_suite(test_character_policy SOURCES custom-characters/test_character_policy.c)
ctr_add_test_suite(test_lap_clock SOURCES test_lap_clock.c)
ctr_add_test_suite(test_frame_clock SOURCES graphics/test_frame_clock.c)
ctr_add_test_suite(test_final_lap SOURCES hud/test_final_lap.c)
ctr_add_test_suite(test_end_tick SOURCES test_end_tick.c)
ctr_add_test_suite(test_native_libpad SOURCES config/test_native_libpad.c ${CMAKE_SOURCE_DIR}/platform/native_libpad.c)
ctr_add_test_suite(test_gamepad SOURCES config/test_gamepad.c ${CMAKE_SOURCE_DIR}/platform/native_libpad.c)
ctr_add_test_suite(test_character_model
    SOURCES custom-characters/test_character_model.c
            ${CMAKE_SOURCE_DIR}/platform/custom-characters/native_character_model.c
            ${CMAKE_SOURCE_DIR}/platform/custom-characters/native_character_library.c
    LIBRARIES SDL3::SDL3
)
ctr_add_test_suite(test_character_import SOURCES custom-characters/test_character_import.c LIBRARIES SDL3::SDL3)
ctr_add_test_suite(test_character_load
    SOURCES custom-characters/test_character_load.c
            ${CMAKE_SOURCE_DIR}/platform/custom-characters/native_character_model.c
            ${CMAKE_SOURCE_DIR}/platform/custom-characters/native_character_textures.c
            ${CMAKE_SOURCE_DIR}/platform/graphics/native_vram_extension.c
    LIBRARIES SDL3::SDL3)
ctr_add_test_suite(test_vram_extension SOURCES graphics/test_vram_extension.c)
ctr_add_test_suite(test_native_text_vertices SOURCES graphics/test_native_text_vertices.c)
ctr_add_test_suite(test_slide_meter SOURCES hud/test_slide_meter.c)
ctr_add_test_suite(test_pos_suffix SOURCES hud/test_pos_suffix.c)
ctr_add_test_suite(test_race_rank_hud SOURCES hud/test_race_rank_hud.c)
ctr_add_test_suite(test_tracker_hud SOURCES hud/test_tracker_hud.c)
if(UNIX)
    target_link_libraries(test_tracker_hud PRIVATE m)
endif()
ctr_add_test_suite(test_pause_background SOURCES graphics/test_pause_background.c)
ctr_add_test_suite(test_race_flag SOURCES graphics/test_race_flag.c)
ctr_add_test_suite(test_beaker_rain SOURCES graphics/test_beaker_rain.c)
ctr_add_test_suite(test_weather_frame SOURCES graphics/test_weather_frame.c)
ctr_add_test_suite(test_draw_env SOURCES graphics/test_draw_env.c)
ctr_add_test_suite(test_gpu_split SOURCES graphics/test_gpu_split.c LIBRARIES SDL3::SDL3)
ctr_add_test_suite(test_anisotropy SOURCES graphics/test_anisotropy.c LIBRARIES SDL3::SDL3)
ctr_add_test_suite(test_cup_standings SOURCES hud/test_cup_standings.c)
ctr_add_test_suite(test_cup_points SOURCES hud/test_cup_points.c)

ctr_add_test_suite(test_disc_images
    SOURCES test_disc_images.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_xa_cache
    SOURCES test_xa_cache.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_language_disc
    SOURCES text/test_language_disc.c
)

ctr_add_test_suite(test_tomlc17
    SOURCES test_tomlc17.c
    LIBRARIES tomlc17
)

ctr_add_test_suite(test_text_catalog
    SOURCES text/test_text_catalog.c ${CMAKE_SOURCE_DIR}/platform/text/native_text_catalog.c
    LIBRARIES tomlc17
)

set(CTR_TEXT_LENGTH_CATALOGS "")
foreach(catalog IN LISTS CTR_SHIPPED_TEXT_CATALOGS)
    if(catalog MATCHES "/(retail|expanded)\\.toml$")
        string(APPEND CTR_TEXT_LENGTH_CATALOGS "    {\"${catalog}\", NATIVE_TEXT_CATALOG_${CMAKE_MATCH_1}},\n")
    endif()
endforeach()
string(REPLACE "NATIVE_TEXT_CATALOG_retail" "NATIVE_TEXT_CATALOG_RETAIL" CTR_TEXT_LENGTH_CATALOGS "${CTR_TEXT_LENGTH_CATALOGS}")
string(REPLACE "NATIVE_TEXT_CATALOG_expanded" "NATIVE_TEXT_CATALOG_EXPANDED" CTR_TEXT_LENGTH_CATALOGS "${CTR_TEXT_LENGTH_CATALOGS}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/text_length_catalogs.h" CONTENT "${CTR_TEXT_LENGTH_CATALOGS}")
ctr_add_test_suite(test_text_lengths
    SOURCES text/test_text_lengths.c ${CMAKE_SOURCE_DIR}/platform/text/native_text_catalog.c ${CMAKE_SOURCE_DIR}/platform/config/native_config.c ${CMAKE_SOURCE_DIR}/platform/config/native_config_ini.c
    LIBRARIES tomlc17
)
target_include_directories(test_text_lengths PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

ctr_add_test_suite(test_text_export
    SOURCES text/test_text_export.c ${CMAKE_SOURCE_DIR}/platform/text/native_text_export.c ${CMAKE_SOURCE_DIR}/platform/text/native_text_catalog.c
    LIBRARIES tomlc17 SDL3::SDL3
)

ctr_add_test_suite(test_text_runtime
    SOURCES text/test_text_runtime.c
    LIBRARIES tomlc17 SDL3::SDL3
)

ctr_add_test_suite(test_language_discovery
    SOURCES text/test_language_discovery.c
    LIBRARIES tomlc17 SDL3::SDL3
)

ctr_add_test_suite(test_track_text
    SOURCES test_track_text.c
)

ctr_add_test_suite(test_custom_cup
    SOURCES custom-cups/test_custom_cup.c
)

ctr_add_test_suite(test_custom_cup_storage
    SOURCES custom-cups/test_custom_cup_storage.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_native_text_edit
    SOURCES text/test_native_text_edit.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_adventure_rules
    SOURCES adventure-rules/test_adventure_rules.c
)

ctr_add_test_suite(test_adventure_retail_parity
    SOURCES adventure-rules/test_adventure_retail_parity.c
)

ctr_add_test_suite(test_adventure_door
    SOURCES adventure-rules/test_adventure_door.c
)

ctr_add_test_suite(test_adventure_session
    SOURCES adventure-rules/test_adventure_session.c
)

ctr_add_test_suite(test_adventure_randomizer
    SOURCES adventure-rules/test_adventure_randomizer.c
)

ctr_add_test_suite(test_adventure_bosses
    SOURCES adventure-rules/test_adventure_bosses.c
)

ctr_add_test_suite(test_adventure_customize
    SOURCES adventure-rules/test_adventure_customize.c
)

ctr_add_test_suite(test_adventure_import
    SOURCES adventure-rules/test_adventure_import.c
)

ctr_add_test_suite(test_adventure_library_menu
    SOURCES adventure-rules/test_adventure_library_menu.c
)

ctr_add_test_suite(test_adventure_save
    SOURCES adventure-rules/test_adventure_save.c
)

ctr_add_test_suite(test_adventure_rules_toml
    SOURCES adventure-rules/test_adventure_rules_toml.c ${CMAKE_SOURCE_DIR}/platform/adventure-rules/native_adventure_rules_toml.c
    LIBRARIES tomlc17
)

ctr_add_test_suite(test_adventure_rules_storage
    SOURCES adventure-rules/test_adventure_rules_storage.c
        ${CMAKE_SOURCE_DIR}/platform/adventure-rules/native_adventure_rules_toml.c
        ${CMAKE_SOURCE_DIR}/platform/native_ini.c
        ${CMAKE_SOURCE_DIR}/platform/native_external_file.c
    LIBRARIES SDL3::SDL3 tomlc17
)

ctr_add_test_suite(test_level_info
    SOURCES test_level_info.c
)

ctr_add_test_suite(test_end_race_camera
    SOURCES test_end_race_camera.c
)

ctr_add_test_suite(test_track_registry
    SOURCES custom-tracks/test_track_registry.c
)

ctr_add_test_suite(test_track_library
    SOURCES custom-tracks/test_track_library.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_import
    SOURCES custom-tracks/test_track_import.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_import_flow
    SOURCES custom-tracks/test_track_import_flow.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_patch
    SOURCES custom-tracks/test_track_patch.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_records
    SOURCES custom-tracks/test_track_records.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_file
    SOURCES custom-tracks/test_track_file.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_validate
    SOURCES custom-tracks/test_track_validate.c
)

ctr_add_test_suite(test_track_minimap
    SOURCES custom-tracks/test_track_minimap.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_track_map
    SOURCES custom-tracks/test_track_map.c
)

ctr_add_test_suite(test_cycle_tex
    SOURCES test_cycle_tex.c
)

ctr_add_test_suite(test_water_visibility
    SOURCES test_water_visibility.c
)

ctr_add_test_suite(test_config_menu
    SOURCES config/test_config_menu.c
)

ctr_add_test_suite(test_scene SOURCES graphics/test_scene.c)
ctr_add_test_suite(test_render_scale
    SOURCES graphics/test_render_scale.c
)

ctr_add_test_suite(test_race_field
    SOURCES test_race_field.c
)
ctr_add_test_suite(test_load_roster SOURCES test_load_roster.c)
ctr_add_test_suite(test_load_queue SOURCES test_load_queue.c)
ctr_add_test_suite(test_load_pacing SOURCES test_load_pacing.c)
ctr_add_test_suite(test_tick_trace SOURCES test_tick_trace.c LIBRARIES SDL3::SDL3)

# The Chaos catalogue and race gate, both header-only, for the same reason.
ctr_add_test_suite(test_chaos_effect
    SOURCES chaos/test_chaos_effect.c
)

ctr_add_test_suite(test_chaos_gate
    SOURCES chaos/test_chaos_gate.c
)

ctr_add_test_suite(test_chaos_runtime
    SOURCES chaos/test_chaos_runtime.c
)

ctr_add_test_suite(test_chaos_personal
    SOURCES chaos/test_chaos_personal.c
)

ctr_add_test_suite(test_chaos_effects
    SOURCES chaos/test_chaos_effects.c
)

ctr_add_test_suite(test_chaos_physics
    SOURCES chaos/test_chaos_physics.c
)

ctr_add_test_suite(test_chaos_gifts
    SOURCES chaos/test_chaos_gifts.c
)

ctr_add_test_suite(test_warpball
    SOURCES test_warpball.c
)

ctr_add_test_suite(test_vehicle_spawn
    SOURCES test_vehicle_spawn.c
)

ctr_add_test_suite(test_chaos_pickup
    SOURCES chaos/test_chaos_pickup.c
)

ctr_add_test_suite(test_chaos_ipc
    SOURCES chaos/test_chaos_ipc.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_howl_sample
    SOURCES test_howl_sample.c
)

ctr_add_test_suite(test_native_cd
    SOURCES test_native_cd.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_chaos_new_file
    SOURCES chaos/test_chaos_new_file.c
)

ctr_add_test_suite(test_chaos_setup
    SOURCES chaos/test_chaos_setup.c
)

ctr_add_test_suite(test_menu_strings
    SOURCES text/test_menu_strings.c
)

ctr_add_test_suite(test_boss_cutscenes
    SOURCES test_boss_cutscenes.c
)

ctr_add_test_suite(test_load_request
    SOURCES test_load_request.c
)

ctr_add_test_suite(test_decal_font_scale
    SOURCES test_decal_font_scale.c
)

ctr_add_test_suite(test_chaos_save
    SOURCES chaos/test_chaos_save.c
)

# test_pgxp.c #includes platform/native_pgxp.c so it reaches the module's
# file-static shadow tables; the repository root on the include path resolves it,
# and it is deliberately absent from SOURCES so it is not compiled twice.
ctr_add_test_suite(test_pgxp
    SOURCES test_pgxp.c
)
ctr_add_test_suite(test_render_pose SOURCES graphics/test_render_pose.c)
ctr_add_test_suite(test_requirement_digits SOURCES graphics/test_requirement_digits.c)
ctr_add_test_suite(test_scene_packets SOURCES graphics/test_scene_packets.c ${CMAKE_SOURCE_DIR}/platform/native_gpu_links.c)
ctr_add_test_suite(test_pgxp_gte SOURCES test_pgxp_gte.c)
if(UNIX)
    target_link_libraries(test_render_pose PRIVATE m)
    target_link_libraries(test_pgxp_gte PRIVATE m)
endif()

ctr_add_test_suite(test_native_config
    SOURCES config/test_native_config.c
    LIBRARIES SDL3::SDL3
)
target_compile_definitions(test_native_config PRIVATE CTR_PRESET_SOURCE_DIR="${CMAKE_SOURCE_DIR}/resources/presets")

ctr_add_test_suite(test_native_controls
    SOURCES config/test_native_controls.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_controls_menu
    SOURCES config/test_controls_menu.c
)

# test_memtrack.c #includes platform/native_memtrack.c so it can read the
# peaks, which are file-static and gated behind CTR_DIAGNOSTICS. It therefore
# needs the same definition the game build has, or the module compiles to
# nothing and the suite would pass without checking anything.
ctr_add_test_suite(test_memtrack
    SOURCES test_memtrack.c
)
target_compile_definitions(test_memtrack PRIVATE CTR_DIAGNOSTICS)

# Header-only, so it needs none of the platform unit.
ctr_add_test_suite(test_draw_distance
    SOURCES graphics/test_draw_distance.c
)

ctr_add_test_suite(test_level_mesh SOURCES graphics/test_level_mesh.c)
target_compile_definitions(test_level_mesh PRIVATE CTR_DIAGNOSTICS)
ctr_add_test_suite(test_level_lod
    SOURCES test_level_lod.c
)

# Compiles game/MAIN/MainDB.c into its own translation unit so the arena budget is
# checked against the real size tables, and platform/native_memory.c for the real
# mempack backing size.
ctr_add_test_suite(test_level_memory_budget
    SOURCES test_level_memory_budget.c
)

# Compiles the real model arena and checkpoint file container.
ctr_add_test_suite(test_model_arena
    SOURCES test_model_arena.c
    LIBRARIES SDL3::SDL3
)

ctr_add_test_suite(test_clip_records
    SOURCES test_clip_records.c
)

ctr_add_test_suite(test_draw_tires
    SOURCES test_draw_tires.c
)
if(UNIX)
    target_link_libraries(test_draw_tires PRIVATE m)
endif()

ctr_add_test_suite(test_widescreen_projection
    SOURCES test_widescreen_projection.c
)
if(UNIX)
    target_link_libraries(test_widescreen_projection PRIVATE m)
endif()

ctr_add_test_suite(test_veh_ground_shadow_footprint
    SOURCES test_veh_ground_shadow_footprint.c
)

# Builds the suites without the game, for when only they are in need.
add_custom_target(tests DEPENDS ${CTR_TEST_SUITES})
