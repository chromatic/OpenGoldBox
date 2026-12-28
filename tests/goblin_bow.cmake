# The Slums' two Goblin Leaders on the battlefield (issue 1255):
# opengold_goblin_bow_tests writes an original-rules party before each one's
# room, and a clean install, with no asset pack and Original combat art,
# fights them (goblin_bow_view_tests.gd). SCRIPT and EXPECTED name another
# check of the same rooms, the record opened in a fight (issue 1259). Godot's
# user data goes to WORK.
include("${CMAKE_CURRENT_LIST_DIR}/find_games.cmake")
if(NOT DEFINED game_folder_POOLRAD)
    message("Skipped: Pool of Radiance's files are not here")
    return()
endif()
if(NOT DEFINED SCRIPT)
    set(SCRIPT goblin_bow_view_tests)
    set(EXPECTED "Goblin bow view passed")
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/home")
set(ENV{OPENGOLD_GOBLIN_BOW_FIXTURES} "${WORK}/fixtures")
execute_process(COMMAND "${FIXTURE_WRITER}" RESULT_VARIABLE written)
if(NOT written STREQUAL "0")
    message(FATAL_ERROR "opengold_goblin_bow_tests did not write the parties")
endif()

foreach(variable HOME APPDATA XDG_DATA_HOME)
    set(ENV{${variable}} "${WORK}/home")
endforeach()
unset(ENV{OPENGOLD_NEW_ART_DIR})
set(ENV{OPENGOLD_SETTINGS_FILE} "${WORK}/home/settings.cfg")
set(ENV{OPENGOLD_LANG} en)
# Easy keeps the save's dice, so every run fights the same fight.
file(WRITE "${WORK}/home/settings.cfg"
    "[game]\npath=\"${game_folder_POOLRAD}\"\ndifficulty=\"easy\"\n\n[art]\ncombat=\"original\"\n\n[combat]\ncombat_speed=0\ncombat_zoom=100\n")
execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DGODOT=${GODOT}" "-DPROJECT=${PROJECT}"
    "-DSCRIPT=${CMAKE_CURRENT_LIST_DIR}/${SCRIPT}.gd"
    "-DEXPECTED=${EXPECTED}" -DTEST_TIMEOUT=270
    -DGRAPHICAL=ON "-DGODOT_ARGS=--fixed-fps;60"
    "-DARGS=--goblin-fixtures=${WORK}/fixtures"
    -P "${CMAKE_CURRENT_LIST_DIR}/run_godot_test.cmake"
    RESULT_VARIABLE result)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The checks failed: ${SCRIPT}")
endif()
file(REMOVE_RECURSE "${WORK}")
