# These checks exercise the executable without Check, Subunit, Python or local data.
set(fits_fixture "")
if(cfitsio_target)
    add_executable(xrif_benchmark_fits_fixture fits_fixture.c)
    target_compile_features(xrif_benchmark_fits_fixture PRIVATE c_std_11)
    target_link_libraries(xrif_benchmark_fits_fixture PRIVATE ${cfitsio_target})
    set(fits_fixture "$<TARGET_FILE:xrif_benchmark_fits_fixture>")
endif()

add_test(NAME benchmark_cli COMMAND "${CMAKE_COMMAND}"
    "-DRUNNER=$<TARGET_FILE:xrif_benchmark>" "-DOPENMP=${XRIF_HAVE_OPENMP}"
    "-DRICE=${XRIF_BENCHMARK_RICE}" "-DBLOSC2=${benchmark_blosc2}"
    "-DJXL=${benchmark_jxl}"
    "-DFITS_FIXTURE=${fits_fixture}" "-DZLIB=${XRIF_HAVE_ZLIB}" "-DXZ=${XRIF_HAVE_XZ}" "-DZSTD=${XRIF_HAVE_ZSTD}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cli.cmake")

add_executable(xrif_benchmark_test test_runner.c)
target_compile_features(xrif_benchmark_test PRIVATE c_std_11)
target_link_libraries(xrif_benchmark_test PRIVATE xrif_benchmark_common)
add_test(NAME benchmark_verification COMMAND xrif_benchmark_test)
set_tests_properties(benchmark_cli benchmark_verification PROPERTIES TIMEOUT 60)

find_package(Python3 3.9 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME benchmark_external COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/test_external.py")
    add_test(NAME benchmark_sweep COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/test_sweep.py" "$<TARGET_FILE:xrif_benchmark>")
    set_tests_properties(benchmark_sweep PROPERTIES TIMEOUT 60)
endif()

if(Python3_Interpreter_FOUND AND TARGET xrif_hybrid_profile)
    add_test(NAME benchmark_hybrid_profile COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/test_hybrid_profile.py"
        "$<TARGET_FILE:xrif_hybrid_profile>" "$<TARGET_FILE:xrif_benchmark>")
endif()
