# Keep documentation and its embedded coverage report together in the build tree.
set(XRIF_DOC_OUTPUT_DIR "${PROJECT_BINARY_DIR}/doc")
set(XRIF_COVERAGE_REPORT_DIR "${XRIF_DOC_OUTPUT_DIR}/html/coverage")
find_package(Doxygen QUIET)

if(DOXYGEN_FOUND)
    configure_file("${PROJECT_SOURCE_DIR}/doc/xrif_cmake.dox.in"
        "${PROJECT_BINARY_DIR}/xrif_doxygen" @ONLY)
    add_custom_target(docs
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${XRIF_DOC_OUTPUT_DIR}"
        COMMAND "${DOXYGEN_EXECUTABLE}" "${PROJECT_BINARY_DIR}/xrif_doxygen"
        COMMAND "${CMAKE_COMMAND}" "-DCOVERAGE_REPORT_DIR=${XRIF_COVERAGE_REPORT_DIR}"
            -P "${PROJECT_SOURCE_DIR}/cmake/ensure_coverage_placeholder.cmake"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/doc"
        COMMENT "Generating XRIF documentation"
        USES_TERMINAL
        VERBATIM)
    add_custom_target(docs_clean
        # In an in-source build the parent directory contains the documentation sources.
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${XRIF_DOC_OUTPUT_DIR}/html"
        VERBATIM)
else()
    message(STATUS "XRIF docs target unavailable: Doxygen is required")
endif()
