# Require both a successful process and the script's completion marker. Godot
# script errors do not consistently produce a nonzero process exit status.
set(display_arguments --headless)
set(virtual_display)
if(GRAPHICAL)
    # A check that reads rendered pixels needs a window, but never the speakers.
    set(display_arguments --audio-driver Dummy)
    include("${CMAKE_CURRENT_LIST_DIR}/virtual_display.cmake")
endif()
if(NOT DEFINED TEST_TIMEOUT)
    set(TEST_TIMEOUT 30)
endif()
# GAME_FINDER (opengold_census) finds the games before HOME moves, as the game
# would, and names Pool of Radiance's folder in OPENGOLD_GAME_DIR.
if(DEFINED GAME_FINDER)
    include("${CMAKE_CURRENT_LIST_DIR}/find_games.cmake")
endif()
# USER_HOME gives the check its own, empty Godot user data and settings.cfg,
# so checks run at the same time never share saves or settings.
if(DEFINED USER_HOME)
    file(REMOVE_RECURSE "${USER_HOME}")
    file(MAKE_DIRECTORY "${USER_HOME}")
    foreach(variable HOME APPDATA XDG_DATA_HOME)
        set(ENV{${variable}} "${USER_HOME}")
    endforeach()
    set(ENV{OPENGOLD_SETTINGS_FILE} "${USER_HOME}/settings.cfg")
endif()
# These combat checks measure moves in feet. Pin their isolated preferences
# so a developer's region does not change the expected combat log.
get_filename_component(check_name "${SCRIPT}" NAME_WE)
if(check_name MATCHES "^(action_surge_view|champion_view|opportunity_view|combat_demo_scene)_tests$"
        AND DEFINED ENV{OPENGOLD_SETTINGS_FILE} AND NOT EXISTS "$ENV{OPENGOLD_SETTINGS_FILE}")
    file(WRITE "$ENV{OPENGOLD_SETTINGS_FILE}" "[interface]\nunits=\"imperial\"\n")
endif()
execute_process(
    COMMAND ${virtual_display} "${GODOT}" ${display_arguments} ${GODOT_ARGS}
        --path "${PROJECT}" --script "${SCRIPT}" -- ${ARGS}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT "${TEST_TIMEOUT}")
message("${output}${errors}")
# Godot can report leaked scene nodes or audio playbacks after a script has
# printed its success marker and quit with status zero.
if("${output}${errors}" MATCHES "ObjectDB instances? (was|were) leaked at exit|RIDs? [^\n]*leaked|[Rr]esources? still in use at exit")
    message(FATAL_ERROR "Godot resource leak: ${SCRIPT}")
endif()
if(NOT result STREQUAL "0" OR NOT output MATCHES "${EXPECTED}" OR
        "${output}${errors}" MATCHES "SCRIPT ERROR|Assertion failed")
    message(FATAL_ERROR "Godot check failed (${result}): ${SCRIPT}")
endif()
