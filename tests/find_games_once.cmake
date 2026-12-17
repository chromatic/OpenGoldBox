# Looks for the games once for a whole run of checks and keeps the answer in
# OUTPUT, for find_games.cmake to read (see there).
#   GAME_FINDER  opengold_census
#   CHECKOUT     the folder the search starts from
#   OUTPUT       where the answer goes
execute_process(COMMAND "${GAME_FINDER}" --find "${CHECKOUT}"
    RESULT_VARIABLE result OUTPUT_FILE "${OUTPUT}.part" ERROR_VARIABLE errors)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The games' folders could not be looked for (${result}): ${errors}")
endif()
# A check that starts as this ends sees the old answer or the new, never half of one.
file(RENAME "${OUTPUT}.part" "${OUTPUT}")
