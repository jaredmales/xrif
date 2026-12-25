cmake_minimum_required(VERSION 3.12)
project(rice_experiment LANGUAGES C)

# Configure this directory explicitly. The parent project's build never enters it.
set(XRIF_BUILD_BENCHMARKS ON CACHE BOOL "Build the common benchmark code")
set(XRIF_BENCHMARK_RICE ON CACHE BOOL "Build the reference Rice codec")
set(XRIF_BENCHMARK_BLOSC2 OFF CACHE STRING "No Blosc2 needed for the Rice experiment")
set(XRIF_BENCHMARK_CFITSIO AUTO CACHE STRING "Read camera cubes when CFITSIO is available")
set(BUILD_TESTING OFF CACHE BOOL "Omit the library test suite")
if(NOT XRIF_BUILD_BENCHMARKS OR NOT XRIF_BENCHMARK_RICE)
    message(FATAL_ERROR "The Rice experiment requires the benchmark runner and reference Rice codec")
endif()
add_subdirectory(../.. xrif EXCLUDE_FROM_ALL)

add_executable(rice_compare compare.c ../../benchmarks/cfitsio/optimized_ricecomp.c)
target_compile_features(rice_compare PRIVATE c_std_11)
target_link_libraries(rice_compare PRIVATE xrif_benchmark_common)

enable_testing()
add_executable(rice_check check.c ../../benchmarks/cfitsio/optimized_ricecomp.c)
target_compile_features(rice_check PRIVATE c_std_11)
target_link_libraries(rice_check PRIVATE xrif_benchmark_common)
add_test(NAME rice_compatibility COMMAND rice_check)
add_test(NAME rice_paired_run COMMAND rice_compare ramp-v1)
