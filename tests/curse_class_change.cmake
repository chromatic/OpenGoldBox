# Curse's change of class at Tilverton's training hall
# (curse_class_change_tests.gd). Skipped unless Pool of Radiance's and Curse's
# files are found (find_games.cmake).
#
# FIXTURE_WRITER (opengold_gold_box_games_tests, given --curse-hall-fixture)
# writes the save of a human fighter a step from the hall; the check runs with
# its own settings.cfg and user data under WORK.
include("${CMAKE_CURRENT_LIST_DIR}/find_games.cmake")
if(NOT DEFINED game_folder_POOLRAD OR NOT DEFINED game_folder_CURSE)
    message("Skipped: Pool of Radiance's or Curse's files are not here")
    return()
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/home")
foreach(variable HOME APPDATA XDG_DATA_HOME)
    set(ENV{${variable}} "${WORK}/home")
endforeach()
set(settings "${WORK}/home/settings.cfg")
set(ENV{OPENGOLD_SETTINGS_FILE} "${settings}")
set(ENV{OPENGOLD_LANG} en)
file(TO_CMAKE_PATH "$ENV{OPENGOLD_GAME_DIR}" game_folder)
file(WRITE "${settings}" "[game]\npath=\"${game_folder}\"\n\n${found_games_settings}\n[interface]\nlanguage=\"en\"\n")

set(fixture "${WORK}/curse-hall.ogs")
set(ENV{OPENGOLD_CURSE_HALL_FIXTURE} "${fixture}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "HOME=${found_games_home}" "${FIXTURE_WRITER}"
    --curse-hall-fixture RESULT_VARIABLE result)
unset(ENV{OPENGOLD_CURSE_HALL_FIXTURE})
if(NOT result STREQUAL "0" OR NOT EXISTS "${fixture}")
    message(FATAL_ERROR "The Curse hall save was not written (${result})")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DGODOT=${GODOT}" "-DPROJECT=${PROJECT}"
    "-DSCRIPT=${CMAKE_CURRENT_LIST_DIR}/curse_class_change_tests.gd" "-DEXPECTED=${EXPECTED}"
    "-DARGS=--hall-save=${fixture}" -DTEST_TIMEOUT=200
    -P "${CMAKE_CURRENT_LIST_DIR}/run_godot_test.cmake"
    RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Godot check failed: curse_class_change_tests")
endif()
