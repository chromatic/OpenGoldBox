set(report_dir "${BUILD_DIR}/coverage-report")
file(REMOVE_RECURSE "${report_dir}")
file(MAKE_DIRECTORY "${report_dir}/profiles")
set(test_selection)
if(NOT PLAYTHROUGHS)
    set(test_selection --label-exclude "^playthrough$")
endif()
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${report_dir}/profiles/%m-%p.profraw"
        "${CTEST}" --test-dir "${BUILD_DIR}" -C "${CONFIG}"
        --output-on-failure --no-tests=error --parallel 6 ${test_selection}
    RESULT_VARIABLE test_result
)

file(GLOB profiles "${report_dir}/profiles/*.profraw")
if(NOT profiles)
    message(FATAL_ERROR "CTest wrote no coverage profiles (exit status ${test_result})")
endif()
file(WRITE "${report_dir}/profiles.txt" "")
foreach(profile IN LISTS profiles)
    file(APPEND "${report_dir}/profiles.txt" "${profile}\n")
endforeach()

set(profile_data "${report_dir}/coverage.profdata")
execute_process(
    COMMAND "${PROFDATA}" merge -sparse
        "--input-files=${report_dir}/profiles.txt" -o "${profile_data}"
    COMMAND_ERROR_IS_FATAL ANY
)
set(coverage_args "${COVERAGE_MAP}" "-instr-profile=${profile_data}")
execute_process(
    COMMAND "${COV}" report ${coverage_args}
    OUTPUT_FILE "${report_dir}/summary.txt"
    COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
    COMMAND "${COV}" show ${coverage_args}
        -format=html -show-branches=count -show-line-counts-or-regions
        "-output-dir=${report_dir}/html"
    COMMAND_ERROR_IS_FATAL ANY
)
message(STATUS "Coverage summary: ${report_dir}/summary.txt")
message(STATUS "Annotated source: ${report_dir}/html/index.html")
if(NOT test_result STREQUAL "0")
    message(FATAL_ERROR "CTest exited with status ${test_result}. Coverage reflects a failing run.")
endif()
