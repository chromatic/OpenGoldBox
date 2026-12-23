get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
string(REGEX MATCH "^[0-9]+" compiler_major "${CMAKE_CXX_COMPILER_VERSION}")
set(coverage_tool_dirs "${compiler_dir}")
if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    execute_process(COMMAND xcrun --find llvm-cov
        OUTPUT_VARIABLE apple_llvm_cov OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    get_filename_component(apple_tool_dir "${apple_llvm_cov}" DIRECTORY)
    list(APPEND coverage_tool_dirs "${apple_tool_dir}")
    set(coverage_tool_names llvm-cov)
    set(profile_tool_names llvm-profdata)
else()
    set(coverage_tool_names llvm-cov-${compiler_major} llvm-cov)
    set(profile_tool_names llvm-profdata-${compiler_major} llvm-profdata)
endif()
find_program(OPENGOLD_LLVM_COV NAMES ${coverage_tool_names} HINTS ${coverage_tool_dirs} REQUIRED)
find_program(OPENGOLD_LLVM_PROFDATA NAMES ${profile_tool_names} HINTS ${coverage_tool_dirs} REQUIRED)

# Link every archive member into a coverage map, even when no test calls it.
# Linking coalesces the redundant inline-function mappings found in archives.
set(coverage_libraries opengold_core opengold_formats opengold_rules
    opengold_original_systems opengold_rules_original opengold_rules_srd5)
list(JOIN coverage_libraries "," whole_archive_libraries)
set(coverage_map_source "${CMAKE_CURRENT_BINARY_DIR}/coverage_map.cpp")
file(GENERATE OUTPUT "${coverage_map_source}" CONTENT "int main() {}\n")
add_executable(opengold_coverage_map EXCLUDE_FROM_ALL "${coverage_map_source}")
target_compile_options(opengold_coverage_map PRIVATE -fno-coverage-mapping -fno-profile-instr-generate)
target_link_libraries(opengold_coverage_map PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,${whole_archive_libraries}>")
set_property(TARGET opengold_coverage_map PROPERTY LINK_LIBRARY_OVERRIDE
    "WHOLE_ARCHIVE,${whole_archive_libraries}")

# Native CTest also uses command-line helpers and the AI lab.
get_property(coverage_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
get_property(ai_lab_targets DIRECTORY dev_tools/ai_lab PROPERTY BUILDSYSTEM_TARGETS)
set(coverage_dependencies)
foreach(target IN LISTS coverage_targets ai_lab_targets)
    get_target_property(target_type "${target}" TYPE)
    if(target_type STREQUAL "EXECUTABLE" OR target_type STREQUAL "STATIC_LIBRARY")
        list(APPEND coverage_dependencies "${target}")
    endif()
endforeach()

add_custom_target(coverage
    COMMAND "${CMAKE_COMMAND}"
        "-DCTEST=${CMAKE_CTEST_COMMAND}"
        "-DPLAYTHROUGHS=${OPENGOLD_COVERAGE_PLAYTHROUGHS}"
        "-DCONFIG=$<CONFIG>"
        "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
        "-DPROFDATA=${OPENGOLD_LLVM_PROFDATA}"
        "-DCOV=${OPENGOLD_LLVM_COV}"
        "-DCOVERAGE_MAP=$<TARGET_FILE:opengold_coverage_map>"
        -P "${CMAKE_CURRENT_LIST_DIR}/run_native_coverage.cmake"
    DEPENDS ${coverage_dependencies}
    USES_TERMINAL
    VERBATIM
)
