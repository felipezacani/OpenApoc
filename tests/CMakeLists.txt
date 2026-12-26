PROJECT (OpenApoc_Tests CXX C)

set (TEST_LIST test_rect test_voxel test_tilemap test_rng test_images
		test_unicode test_colour test_backtrace test_strings
		test_gravlift_lineoffire test_squad_assignment test_fixed_step test_present_area)

foreach(TEST ${TEST_LIST})
		add_executable(${TEST} ${TEST}.cpp)
		# Just add all libs?
		target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
				OpenApoc_GameState)
		target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
		add_test(NAME ${TEST} COMMAND ${TEST}
				--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)
endforeach()

# test_serialize requires args so needs to be slightly separate
set(TEST test_serialize)
add_executable(${TEST} ${TEST}.cpp)
# Just add all libs?
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST}_difficulty0 COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_lab_assignment requires args (same as test_serialize)
set(TEST test_lab_assignment)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_gravlift_lof and test_gravlift_ai_battle are manual investigation
# harnesses that boot a real battle in one of the base game's grav-lift tilesets
# to exercise the real voxel/AI code paths, which needs the fully extracted
# tileset/map/gamestate data CI's minimal cd.iso does not provide. They are
# deliberately not add_test()-ed; build and run them by hand (see the header
# comment in each .cpp for arguments).
set(TEST test_gravlift_lof)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)

set(TEST test_gravlift_ai_battle)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework OpenApoc_GameState)

# Manual diagnostic harness for issue #647, run by hand against its
# attached savegame; deliberately not add_test'd.

# Standalone harness, run by hand against a savegame; deliberately not add_test'd.
set(TEST test_mission_end_recheck)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)

# Standalone harness for crashed vehicle recovery throughput. Not wired to
# add_test: it is a manually-run before/after comparison, not a regression gate.
set(TEST test_crashed_vehicle_recovery)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)

# test_city_dimension_gate requires args (same as test_serialize)
set(TEST test_city_dimension_gate)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_org_relations requires args (same as test_serialize)
set(TEST test_org_relations)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_alien_lifecycle requires args (same as test_serialize)
set(TEST test_alien_lifecycle)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_game_end requires args (same as test_serialize)
set(TEST test_game_end)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_funding requires args (same as test_serialize)
set(TEST test_funding)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_research requires args (same as test_serialize)
set(TEST test_research)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_battle_ai requires args (same as test_serialize)
set(TEST test_battle_ai)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_vehicle_ai requires args (same as test_serialize)
set(TEST test_vehicle_ai)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data
		--Game.ModPath=${CMAKE_SOURCE_DIR}/data/mods)

# test_all_out_attack requires args (same as test_serialize)
set(TEST test_all_out_attack)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_alien_dimension requires args (same as test_serialize)
set(TEST test_alien_dimension)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)


# test_messages requires args (same as test_serialize)
set(TEST test_messages)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_agent_facilities requires args (same as test_serialize)
set(TEST test_agent_facilities)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_organisations requires args (same as test_serialize)
set(TEST test_organisations)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# test_music requires args (same as test_serialize)
set(TEST test_music)
add_executable(${TEST} ${TEST}.cpp)
target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
		OpenApoc_GameState)
target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
add_test(NAME ${TEST} COMMAND ${TEST}
		${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
		${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
		--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)

# Tests named test_og_*.cpp load the base game state like test_serialize. They are found by name,
# so adding one needs no change here (and independent changes never touch this file).
file(GLOB OG_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_og_*.cpp)
foreach(SRC ${OG_TESTS})
	get_filename_component(TEST ${SRC} NAME_WE)
	add_executable(${TEST} ${SRC})
	target_link_libraries(${TEST} OpenApoc_Library OpenApoc_Framework
			OpenApoc_GameState)
	# The tests of screen drawing need the game UI
	if ("${TEST}" STREQUAL "test_og_base_minimap" OR "${TEST}" STREQUAL "test_og_review_briefing")
		target_link_libraries(${TEST} OpenApoc_GameUI)
	endif()
	target_compile_definitions(${TEST} PRIVATE -DUNIT_TEST)
	add_test(NAME ${TEST} COMMAND ${TEST}
			${CMAKE_SOURCE_DIR}/data/mods/base/data/submods/org.openapoc.base/difficulty0
			${CMAKE_SOURCE_DIR}/data/mods/base/base_gamestate
			--Framework.CD=${CD_PATH} --Framework.Data=${CMAKE_SOURCE_DIR}/data)
endforeach()

# Renderer conformance (doc/sdl-gpu-renderer-plan.md, section 4). Both programs are always built.
# Their tests open a window and need a GPU or a software driver, so they are only registered when
# OPENAPOC_GPU_TESTS is on; they carry the label "gpu". Each renderer in
# OPENAPOC_GPU_TEST_RENDERERS draws the cases, and every one other than the reference is compared
# with the reference, allowing only the differences listed in render_known_differences.txt.
add_executable(test_render_conformance test_render_conformance.cpp)
target_link_libraries(test_render_conformance OpenApoc_Library OpenApoc_Framework)
target_compile_definitions(test_render_conformance PRIVATE -DUNIT_TEST)
add_executable(test_render_scenes test_render_scenes.cpp)
target_link_libraries(test_render_scenes OpenApoc_Library OpenApoc_Framework OpenApoc_GameState
		OpenApoc_GameUI)
target_compile_definitions(test_render_scenes PRIVATE -DUNIT_TEST)
add_executable(test_render_compare test_render_compare.cpp)
target_link_libraries(test_render_compare OpenApoc_LibLodepng)
target_include_directories(test_render_compare PRIVATE ${CMAKE_SOURCE_DIR})

option(OPENAPOC_GPU_TESTS "Register the renderer tests, which need a display" OFF)
set(OPENAPOC_GPU_TEST_REFERENCE "GLES_3_0" CACHE STRING "Renderer the others are compared with")
set(OPENAPOC_GPU_TEST_RENDERERS "GLES_3_0;GL_2_0;SDL_GPU" CACHE STRING
		"Renderers the GPU tests run")
# SDL_GPU runs in debug mode (Vulkan validation layer, Metal checks), and a validation message fails
# the test even though the program carries on
set(RENDER_TEST_ENVIRONMENT "SDL_ASSERT=abort;OPENAPOC_GPU_DEBUG=1")
set(RENDER_TEST_FAILURE "Validation Error|VUID-")
if (OPENAPOC_GPU_TESTS)
	foreach(RENDERER ${OPENAPOC_GPU_TEST_RENDERERS})
		set(OUT ${CMAKE_BINARY_DIR}/render/conformance/${RENDERER})
		file(MAKE_DIRECTORY ${OUT})
		add_test(NAME render_conformance_${RENDERER} COMMAND test_render_conformance ${OUT}
				--Framework.Renderers=${RENDERER} --Framework.CD=${CD_PATH}
				--Framework.Data=${CMAKE_SOURCE_DIR}/data --Config.File=${OUT}/settings.conf
				--Framework.Screen.Width=1280 --Framework.Screen.Height=720
				--Framework.Screen.Mode=windowed --Framework.Screen.ScaleX=100
				--Framework.Screen.ScaleY=100 --Framework.Screen.AutoScale=0
				--Framework.Audio.Mute=1 --Logger.dialogLevel=0)
		# Errors go to the log only: no dialog may wait for a click, and an SDL assertion fails
		# the test instead of asking
		set_tests_properties(render_conformance_${RENDERER} PROPERTIES LABELS gpu
				FIXTURES_SETUP render_${RENDERER} ENVIRONMENT "${RENDER_TEST_ENVIRONMENT}"
				FAIL_REGULAR_EXPRESSION "${RENDER_TEST_FAILURE}")
	endforeach()
	foreach(RENDERER ${OPENAPOC_GPU_TEST_RENDERERS})
		if (NOT "${RENDERER}" STREQUAL "${OPENAPOC_GPU_TEST_REFERENCE}")
			add_test(NAME render_compare_${RENDERER} COMMAND test_render_compare
					${CMAKE_BINARY_DIR}/render/conformance/${OPENAPOC_GPU_TEST_REFERENCE}
					${CMAKE_BINARY_DIR}/render/conformance/${RENDERER}
					--allow ${CMAKE_CURRENT_SOURCE_DIR}/render_known_differences.txt
					--pair ${RENDERER}:${OPENAPOC_GPU_TEST_REFERENCE})
			set_tests_properties(render_compare_${RENDERER} PROPERTIES LABELS gpu
					FIXTURES_REQUIRED "render_${RENDERER};render_${OPENAPOC_GPU_TEST_REFERENCE}")
		endif()
	endforeach()
endif()

# The scene captures need the full CD and the extracted mods, which CI's minimal CD lacks. Scenes
# are only comparable between renderers on the same platform: the game's own random numbers come
# out differently with another C++ library.
option(OPENAPOC_GPU_SCENE_TESTS "Register the renderer scene tests (needs the full CD)" OFF)
if (OPENAPOC_GPU_TESTS AND OPENAPOC_GPU_SCENE_TESTS)
	foreach(RENDERER ${OPENAPOC_GPU_TEST_RENDERERS})
		set(OUT ${CMAKE_BINARY_DIR}/render/scenes/${RENDERER})
		file(MAKE_DIRECTORY ${OUT})
		add_test(NAME render_scenes_${RENDERER} COMMAND test_render_scenes ${OUT}
				--Framework.Renderers=${RENDERER} --Framework.CD=${CD_PATH}
				--Framework.Data=${CMAKE_SOURCE_DIR}/data --Game.ModPath=${CMAKE_SOURCE_DIR}/data/mods
				--Config.File=${OUT}/settings.conf --Framework.Screen.Width=1280
				--Framework.Screen.Height=720 --Framework.Screen.Mode=windowed
				--Framework.Screen.ScaleX=100 --Framework.Screen.ScaleY=100
				--Framework.Screen.AutoScale=0 --Framework.Audio.Mute=1 --Logger.dialogLevel=0
				--OpenApoc.NewFeature.SeedRng=0)
		set_tests_properties(render_scenes_${RENDERER} PROPERTIES LABELS gpu
				FIXTURES_SETUP render_scenes_${RENDERER} ENVIRONMENT "${RENDER_TEST_ENVIRONMENT}"
				FAIL_REGULAR_EXPRESSION "${RENDER_TEST_FAILURE}")
		# A 75% display scale sends the whole frame through the linear scale pass
		set(OUT ${CMAKE_BINARY_DIR}/render/scenes_scaled/${RENDERER})
		file(MAKE_DIRECTORY ${OUT})
		add_test(NAME render_scenes_scaled_${RENDERER} COMMAND test_render_scenes ${OUT}
				main_menu,city --Framework.Renderers=${RENDERER} --Framework.CD=${CD_PATH}
				--Framework.Data=${CMAKE_SOURCE_DIR}/data --Game.ModPath=${CMAKE_SOURCE_DIR}/data/mods
				--Config.File=${OUT}/settings.conf --Framework.Screen.Width=1280
				--Framework.Screen.Height=720 --Framework.Screen.Mode=windowed
				--Framework.Screen.ScaleX=75 --Framework.Screen.ScaleY=75
				--Framework.Screen.AutoScale=0 --Framework.Audio.Mute=1 --Logger.dialogLevel=0
				--OpenApoc.NewFeature.SeedRng=0)
		set_tests_properties(render_scenes_scaled_${RENDERER} PROPERTIES LABELS gpu
				FIXTURES_SETUP render_scenes_${RENDERER} ENVIRONMENT "${RENDER_TEST_ENVIRONMENT}"
				FAIL_REGULAR_EXPRESSION "${RENDER_TEST_FAILURE}")
	endforeach()
	foreach(RENDERER ${OPENAPOC_GPU_TEST_RENDERERS})
		if (NOT "${RENDERER}" STREQUAL "${OPENAPOC_GPU_TEST_REFERENCE}")
			add_test(NAME render_scenes_compare_${RENDERER} COMMAND test_render_compare
					${CMAKE_BINARY_DIR}/render/scenes/${OPENAPOC_GPU_TEST_REFERENCE}
					${CMAKE_BINARY_DIR}/render/scenes/${RENDERER} --ignore-alpha
					--allow ${CMAKE_CURRENT_SOURCE_DIR}/render_known_differences.txt
					--pair ${RENDERER}:${OPENAPOC_GPU_TEST_REFERENCE})
			set_tests_properties(render_scenes_compare_${RENDERER} PROPERTIES LABELS gpu
					FIXTURES_REQUIRED
					"render_scenes_${RENDERER};render_scenes_${OPENAPOC_GPU_TEST_REFERENCE}")
			add_test(NAME render_scenes_scaled_compare_${RENDERER} COMMAND test_render_compare
					${CMAKE_BINARY_DIR}/render/scenes_scaled/${OPENAPOC_GPU_TEST_REFERENCE}
					${CMAKE_BINARY_DIR}/render/scenes_scaled/${RENDERER} --ignore-alpha
					--allow ${CMAKE_CURRENT_SOURCE_DIR}/render_known_differences.txt
					--pair ${RENDERER}:${OPENAPOC_GPU_TEST_REFERENCE})
			set_tests_properties(render_scenes_scaled_compare_${RENDERER} PROPERTIES LABELS gpu
					FIXTURES_REQUIRED
					"render_scenes_${RENDERER};render_scenes_${OPENAPOC_GPU_TEST_REFERENCE}")
		endif()
	endforeach()
endif()
