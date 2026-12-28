# All tests consume the actual library target's include/link requirements.
set(xrif_tests
    xrif_test_init
    xrif_test_api
    xrif_test_contracts
    xrif_test_codec_failures
    xrif_test_registry
    xrif_test_increment
    xrif_test_whitenoise
    xrif_test_difference_previous0_whitenoise
    xrif_test_difference_previous_whitenoise
    xrif_test_difference_first_whitenoise
    xrif_test_difference_pixel0_whitenoise
    xrif_test_difference_pixelL_whitenoise
    xrif_test_ascii
    xrif_test_sizes
    xrif_test_allocations
    xrif_test_capacities
    xrif_test_fastlz_bounds
    xrif_test_decoder_bounds
    xrif_test_pixel_parallel
    xrif_test_packed_parallel
    xrif_test_mean
    xrif_test_wide
    xrif_test_timespec
    xrif_test_xz
    xrif_test_zlib_adaptive
    xrif_test_hybrid
    xrif_test_rice
    xrif_test_configuration)
foreach(test IN LISTS xrif_tests)
    add_executable(${test} ${test}.c)
endforeach()

# Substitute only the zlib adapter to force small windows without large allocations.
if(XRIF_HAVE_ZLIB)
    add_executable(xrif_test_configuration_zlib_failures xrif_test_configuration.c)
    target_compile_definitions(xrif_test_configuration_zlib_failures PRIVATE XRIF_TEST_ZLIB_FAILURES=1)
    list(APPEND xrif_tests xrif_test_configuration_zlib_failures)
    foreach(base xrif_test_sizes xrif_test_decoder_bounds)
        set(test ${base}_zlib_windows)
        add_executable(${test} ${base}.c ../src/xrif_compress_zlib.c)
        target_compile_definitions(${test} PRIVATE XRIF_ZLIB_WINDOW_SIZE=17)
        list(APPEND xrif_tests ${test})
    endforeach()
endif()
foreach(test IN LISTS xrif_tests)
    target_link_libraries(${test} PRIVATE xrif-static PkgConfig::CHECK PkgConfig::SUBUNIT)
    if(XRIF_BUILD_COVERAGE)
        # Also instrument adapters compiled directly into fault-injection tests.
        target_compile_options(${test} PRIVATE --coverage -O0 -g -fprofile-update=atomic)
    endif()
    add_test(NAME ${test} COMMAND ${test})
endforeach()
# The ASCII regression reads ../src/xrif.h relative to this directory.
set_tests_properties(xrif_test_ascii PROPERTIES WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
