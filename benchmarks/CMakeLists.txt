# Benchmarks consume the same public includes and feature flags as an external C client.
set(benchmark_revision "")
if(EXISTS "${PROJECT_SOURCE_DIR}/.git")
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --verify HEAD
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE benchmark_revision
            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(NOT benchmark_revision MATCHES "^[0-9a-f]+$")
            set(benchmark_revision "")
        endif()
    endif()
endif()

set(xrif_runner_sources runner.c synthetic.c xrif_backend.c mean.c spatial.c)
add_library(xrif_benchmark_common STATIC ${xrif_runner_sources})
target_compile_features(xrif_benchmark_common PRIVATE c_std_11)
target_compile_definitions(xrif_benchmark_common PRIVATE
    BENCH_REVISION="${benchmark_revision}" BENCH_BUILD_TYPE="$<CONFIG>")
target_link_libraries(xrif_benchmark_common PUBLIC xrif::xrif-shared)

# Keep optional dependencies private to the benchmark executables.
function(benchmark_dependency feature library header)
    set(package "${library}")
    if(feature STREQUAL "JXL")
        set(package libjxl)
    endif()
    set(option_name XRIF_BENCHMARK_${feature})
    set(${option_name} AUTO CACHE STRING "${feature} support for benchmarks (AUTO, ON, OFF)")
    set_property(CACHE ${option_name} PROPERTY STRINGS AUTO ON OFF)
    string(TOUPPER "${${option_name}}" mode)
    if(NOT mode MATCHES "^(AUTO|ON|OFF)$")
        message(FATAL_ERROR "${option_name} must be AUTO, ON or OFF")
    endif()

    set(dependency "")
    if(NOT mode STREQUAL "OFF")
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(BENCH_${feature} QUIET IMPORTED_TARGET ${package})
        endif()
        if(TARGET PkgConfig::BENCH_${feature})
            set(dependency PkgConfig::BENCH_${feature})
        else()
            find_path(BENCH_${feature}_INCLUDE_DIR ${header})
            find_library(BENCH_${feature}_LIBRARY NAMES ${library})
            if(BENCH_${feature}_INCLUDE_DIR AND BENCH_${feature}_LIBRARY)
                set(dependency xrif_benchmark_${library})
                add_library(${dependency} UNKNOWN IMPORTED)
                set_target_properties(${dependency} PROPERTIES
                    IMPORTED_LOCATION "${BENCH_${feature}_LIBRARY}"
                    INTERFACE_INCLUDE_DIRECTORIES "${BENCH_${feature}_INCLUDE_DIR}")
            endif()
        endif()
        # Older Blosc2 installations may lack the context accessors used to verify settings.
        if(dependency AND feature STREQUAL "BLOSC2")
            include(CheckCSourceCompiles)
            set(CMAKE_REQUIRED_LIBRARIES "${dependency}")
            unset(BENCH_BLOSC2_CONTEXT_API CACHE)
            check_c_source_compiles([=[
                #include <blosc2.h>
                int main(void) {
                    blosc2_cparams c = BLOSC2_CPARAMS_DEFAULTS;
                    blosc2_dparams d = BLOSC2_DPARAMS_DEFAULTS;
                    blosc2_context *enc = blosc2_create_cctx(c);
                    blosc2_context *dec = blosc2_create_dctx(d);
                    int rc = blosc2_ctx_get_cparams(enc, &c) || blosc2_ctx_get_dparams(dec, &d);
                    blosc2_free_ctx(enc);
                    blosc2_free_ctx(dec);
                    return rc || blosc2_compname_to_compcode("zstd") != BLOSC_ZSTD;
                }
            ]=] BENCH_BLOSC2_CONTEXT_API)
            if(NOT BENCH_BLOSC2_CONTEXT_API)
                set(dependency "")
            endif()
        endif()
        if(dependency AND feature STREQUAL "JXL")
            include(CheckCSourceCompiles)
            set(CMAKE_REQUIRED_LIBRARIES "${dependency}")
            unset(BENCH_JXL_FRAME_API CACHE)
            check_c_source_compiles([=[
                #include <jxl/encode.h>
                #include <jxl/decode.h>
                int main(void) {
                    JxlEncoder *enc = JxlEncoderCreate(NULL);
                    JxlEncoderFrameSettings *frame = JxlEncoderFrameSettingsCreate(enc, NULL);
                    int rc = JxlEncoderSetFrameLossless(frame, JXL_TRUE) ||
                        JxlEncoderFrameSettingsSetOption(frame, JXL_ENC_FRAME_SETTING_EFFORT, 1);
                    JxlEncoderDestroy(enc);
                    return rc || JxlEncoderVersion() != JxlDecoderVersion();
                }
            ]=] BENCH_JXL_FRAME_API)
            if(NOT BENCH_JXL_FRAME_API)
                set(dependency "")
            endif()
        endif()
        if(NOT dependency AND mode STREQUAL "ON")
            message(FATAL_ERROR "${option_name}=ON requires compatible ${feature} headers and library")
        endif()
    endif()
    set(${library}_target "${dependency}" PARENT_SCOPE)
endfunction()

benchmark_dependency(CFITSIO cfitsio fitsio.h)
benchmark_dependency(BLOSC2 blosc2 blosc2.h)
benchmark_dependency(JXL jxl jxl/encode.h)
option(XRIF_BENCHMARK_RICE "Build the vendored Rice comparison" ON)

if(cfitsio_target)
    target_sources(xrif_benchmark_common PRIVATE fits_input.c)
    target_link_libraries(xrif_benchmark_common PRIVATE ${cfitsio_target})
endif()
if(XRIF_BENCHMARK_RICE)
    target_sources(xrif_benchmark_common PRIVATE cfitsio/ricecomp.c)
endif()
if(blosc2_target)
    target_link_libraries(xrif_benchmark_common PRIVATE ${blosc2_target})
endif()
if(XRIF_BENCHMARK_RICE OR blosc2_target)
    target_sources(xrif_benchmark_common PRIVATE comparisons.c)
endif()
if(jxl_target)
    target_sources(xrif_benchmark_common PRIVATE jxl_backend.c)
    target_link_libraries(xrif_benchmark_common PRIVATE ${jxl_target})
endif()
foreach(feature cfitsio blosc2 jxl)
    set(benchmark_${feature} 0)
    if(${feature}_target)
        set(benchmark_${feature} 1)
    endif()
endforeach()
target_compile_definitions(xrif_benchmark_common PUBLIC
    BENCH_HAVE_CFITSIO=${benchmark_cfitsio}
    BENCH_HAVE_RICE=$<BOOL:${XRIF_BENCHMARK_RICE}>
    BENCH_HAVE_JXL=${benchmark_jxl}
    BENCH_HAVE_BLOSC2=${benchmark_blosc2})

add_executable(xrif_benchmark main.c)
target_compile_features(xrif_benchmark PRIVATE c_std_11)
target_link_libraries(xrif_benchmark PRIVATE xrif_benchmark_common)

option(XRIF_BENCHMARK_HYBRID_PROFILE "Build single-worker Hybrid CPU diagnostics on Linux" OFF)
if(XRIF_BENCHMARK_HYBRID_PROFILE)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT XRIF_HAVE_ZLIB OR NOT XRIF_HAVE_ZSTD)
        message(FATAL_ERROR "Hybrid profiling requires Linux, zlib and Zstd")
    endif()
    # Compile just the instrumented codec into the executable. The static archive
    # supplies the other XRIF objects, leaving both installed libraries untouched.
    add_executable(xrif_hybrid_profile main.c ${xrif_runner_sources} hybrid_profile.c ../src/xrif_compress_hybrid.c)
    target_compile_features(xrif_hybrid_profile PRIVATE c_std_11)
    target_include_directories(xrif_hybrid_profile PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(xrif_hybrid_profile PRIVATE XRIF_PROFILE_HYBRID=1
        BENCH_REVISION="${benchmark_revision}" BENCH_BUILD_TYPE="$<CONFIG>"
        BENCH_HAVE_CFITSIO=${benchmark_cfitsio} BENCH_HAVE_RICE=0 BENCH_HAVE_JXL=0 BENCH_HAVE_BLOSC2=0)
    target_link_libraries(xrif_hybrid_profile PRIVATE xrif::xrif-static)
    set(XRIF_PROFILE_ZLIB_ARCHIVE "" CACHE FILEPATH "Optional static zlib for GNU gprof on glibc")
    if(XRIF_PROFILE_ZLIB_ARCHIVE)
        target_compile_definitions(xrif_hybrid_profile PRIVATE XRIF_PROFILE_GPROF=1)
        set_property(TARGET xrif_hybrid_profile APPEND_STRING PROPERTY LINK_FLAGS " -pg")
        target_link_libraries(xrif_hybrid_profile PRIVATE "${XRIF_PROFILE_ZLIB_ARCHIVE}")
    endif()
    if(cfitsio_target)
        target_sources(xrif_hybrid_profile PRIVATE fits_input.c)
        target_link_libraries(xrif_hybrid_profile PRIVATE ${cfitsio_target})
    endif()
endif()
message(STATUS "XRIF benchmark: synthetic INT16, FITS=${benchmark_cfitsio}, LZ4, LZ4HC, FastLZ, XRIF Rice, zlib=${XRIF_HAVE_ZLIB}, Zstd=${XRIF_HAVE_ZSTD}, XZ=${XRIF_HAVE_XZ}, OpenMP=${XRIF_HAVE_OPENMP}")

message(STATUS "XRIF benchmark comparisons: Rice=${XRIF_BENCHMARK_RICE}, Blosc2=${benchmark_blosc2}, JPEG XL=${benchmark_jxl}")

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
