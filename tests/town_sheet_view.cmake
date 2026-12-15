# A party member's character sheet under the original rules, on the
# exploration screen: opengold_character_sheet_tests writes the party
# (OPENGOLD_SHEET_FIXTURES), and a fresh Godot game loads it through Load
# game and opens its members' sheets. Godot's user data goes to WORK.
include("${CMAKE_CURRENT_LIST_DIR}/find_games.cmake")
if(NOT DEFINED game_folder_POOLRAD)
    message("Skipped: Pool of Radiance's files are not here")
    return()
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/home")
set(ENV{OPENGOLD_SHEET_FIXTURES} "${WORK}/fixtures")
execute_process(COMMAND "${FIXTURE_WRITER}" RESULT_VARIABLE written)
if(NOT written STREQUAL "0" OR NOT EXISTS "${WORK}/fixtures/sheet.ogs")
    message(FATAL_ERROR "opengold_character_sheet_tests did not write the sheet fixture")
endif()

foreach(variable HOME APPDATA XDG_DATA_HOME)
    set(ENV{${variable}} "${WORK}/home")
endforeach()
set(ENV{OPENGOLD_SETTINGS_FILE} "${WORK}/home/settings.cfg")
set(ENV{OPENGOLD_LANG} en)
execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DGODOT=${GODOT}" "-DPROJECT=${PROJECT}"
    "-DSCRIPT=${CMAKE_CURRENT_LIST_DIR}/town_sheet_view_tests.gd"
    "-DEXPECTED=Town sheet view passed" -DTEST_TIMEOUT=200 -DGRAPHICAL=ON
    "-DARGS=--sheet-fixture=${WORK}/fixtures/sheet.ogs"
    -P "${CMAKE_CURRENT_LIST_DIR}/run_godot_test.cmake"
    RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The town sheet view checks failed")
endif()
file(REMOVE_RECURSE "${WORK}")
