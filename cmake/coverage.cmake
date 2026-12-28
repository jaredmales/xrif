# Adapted from mxlib's isolated GCC/LCOV coverage workflow.
set(XRIF_COVERAGE_TEST_TIMEOUT 900 CACHE STRING "Per-suite CTest timeout in seconds for coverage")
set(XRIF_COVERAGE_JOBS 2 CACHE STRING "Number of compilation jobs in the private coverage build")
foreach(setting XRIF_COVERAGE_TEST_TIMEOUT XRIF_COVERAGE_JOBS)
    if(NOT "${${setting}}" MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "${setting} must be a positive integer")
    endif()
endforeach()
set(XRIF_COVERAGE_BUILD_DIR "${PROJECT_BINARY_DIR}/coverage-build")
find_program(XRIF_LCOV_EXECUTABLE lcov)
find_program(XRIF_GENHTML_EXECUTABLE genhtml)
string(REGEX MATCH "^[0-9]+" _xrif_gcc_major "${CMAKE_C_COMPILER_VERSION}")
find_program(XRIF_GCOV_EXECUTABLE NAMES "gcov-${_xrif_gcc_major}" gcov)

if(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_CROSSCOMPILING
        AND XRIF_LCOV_EXECUTABLE AND XRIF_GENHTML_EXECUTABLE AND XRIF_GCOV_EXECUTABLE)
    foreach(codec ZLIB ZSTD XZ)
        if(XRIF_HAVE_${codec})
            set(XRIF_COVERAGE_${codec} ON)
        else()
            set(XRIF_COVERAGE_${codec} OFF)
        endif()
    endforeach()
    if(XRIF_HAVE_OPENMP)
        set(XRIF_COVERAGE_DISABLE_OPENMP OFF)
    else()
        set(XRIF_COVERAGE_DISABLE_OPENMP ON)
    endif()

    # A cache file preserves paths and semicolon-separated lists without shell escaping.
    configure_file("${PROJECT_SOURCE_DIR}/cmake/coverage_cache.cmake.in"
        "${PROJECT_BINARY_DIR}/coverage_cache.cmake" @ONLY)
    foreach(library IN LISTS OpenMP_C_LIB_NAMES)
        file(APPEND "${PROJECT_BINARY_DIR}/coverage_cache.cmake"
            "set(OpenMP_${library}_LIBRARY [==[${OpenMP_${library}_LIBRARY}]==] CACHE FILEPATH \"\" FORCE)\n")
    endforeach()
    configure_file("${PROJECT_SOURCE_DIR}/cmake/run_coverage.cmake.in"
        "${PROJECT_BINARY_DIR}/run_coverage.cmake" @ONLY)
    add_custom_target(coverage
        COMMAND "${CMAKE_COMMAND}" -P "${PROJECT_BINARY_DIR}/run_coverage.cmake"
        COMMENT "Building, testing, and measuring XRIF coverage"
        USES_TERMINAL
        VERBATIM)
    if(TARGET docs)
        add_dependencies(coverage docs)
    endif()
else()
    message(STATUS "XRIF coverage target unavailable: native GCC, gcov, lcov, and genhtml are required")
endif()

add_custom_target(coverage_clean
    COMMAND "${CMAKE_COMMAND}" -E remove_directory "${XRIF_COVERAGE_BUILD_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E remove_directory "${PROJECT_BINARY_DIR}/coverage-html"
    COMMAND "${CMAKE_COMMAND}" -E remove_directory "${XRIF_COVERAGE_REPORT_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E remove -f
        "${PROJECT_BINARY_DIR}/coverage_baseline.info"
        "${PROJECT_BINARY_DIR}/coverage_runtime.info"
        "${PROJECT_BINARY_DIR}/coverage.info"
        "${PROJECT_BINARY_DIR}/coverage_project.info"
        "${PROJECT_BINARY_DIR}/coverage_filtered.info"
    COMMAND "${CMAKE_COMMAND}" "-DCOVERAGE_REPORT_DIR=${XRIF_COVERAGE_REPORT_DIR}"
        -P "${PROJECT_SOURCE_DIR}/cmake/ensure_coverage_placeholder.cmake"
    VERBATIM)
