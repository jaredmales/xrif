

# list of source files
set(libsrc xrif.c
           xrif_registry.c
           xrif_difference_previous0.c
           xrif_difference_previous.c 
           xrif_difference_first.c 
           xrif_difference_pixel0.c
           xrif_difference_pixelL.c 
           xrif_difference_bayer.c 
           xrif_reorder_bytepack.c
           xrif_reorder_bytepack_renibble.c
           xrif_reorder_bitpack.c
           xrif_bitpack_predict.c
           xrif_difference_mean.c
           xrif_wide.c
           xrif_paeth.c
           xrif_timespec.c
           xrif_compress_lz4.c 
           xrif_compress_lz4hc.c 
           xrif_compress_fastlz.c 
           xrif_compress_optional.c
           xrif_compress_hybrid.c
           xrif_compress_rice.c
           optimized_ricecomp.c
           lz4/lz4.c 
           lz4/lz4hc.c 
           fastlz/fastlz.h 
           fastlz/fastlz.c
   )

if(XRIF_HAVE_ZLIB)
    list(APPEND libsrc xrif_compress_zlib.c xrif_zlib_adaptive.c)
endif()
if(XRIF_HAVE_XZ)
    list(APPEND libsrc xrif_compress_xz.c)
endif()
if(XRIF_HAVE_ZSTD)
    list(APPEND libsrc xrif_compress_zstd.c)
endif()

add_library(objlib OBJECT ${libsrc})
set_target_properties(objlib PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
# The C implementation needs C11; C++-only consumers do not inherit a C feature check.
target_compile_features(objlib PRIVATE c_std_11)
# Retain the existing optimized build policy, scoped to the C implementation.
if(XRIF_BUILD_COVERAGE)
    target_compile_options(objlib PRIVATE --coverage -O0 -g -fprofile-update=atomic)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(objlib PRIVATE -O3)
endif()
add_library(xrif-shared SHARED $<TARGET_OBJECTS:objlib>)
add_library(xrif-static STATIC $<TARGET_OBJECTS:objlib>)
# Keep old pointer-based binaries from loading the incompatible ID-based ABI.
set_target_properties(xrif-shared PROPERTIES OUTPUT_NAME xrif-2)
set_target_properties(xrif-static PROPERTIES OUTPUT_NAME xrif)
add_library(xrif::xrif-shared ALIAS xrif-shared)
add_library(xrif::xrif-static ALIAS xrif-static)

if(XRIF_BUILD_COVERAGE)
    # Link flags via target_link_libraries retain compatibility with CMake 3.12.
    target_link_libraries(xrif-shared PRIVATE --coverage)
    target_link_libraries(xrif-static INTERFACE --coverage)

    # Inventory all compiled project translation units, including untested ones.
    set(coverage_sources "")
    foreach(source IN LISTS libsrc)
        if(source MATCHES "^(lz4|fastlz)/" OR NOT source MATCHES "\\.c$")
            continue()
        endif()
        if(source STREQUAL "xrif_compress_optional.c" AND XRIF_HAVE_ZLIB AND XRIF_HAVE_ZSTD)
            continue() # This translation unit has no functions in this configuration.
        endif()
        string(APPEND coverage_sources "src/${source}\n")
    endforeach()
    file(WRITE "${PROJECT_BINARY_DIR}/coverage_expected_sources.txt" "${coverage_sources}")
endif()

foreach(library objlib xrif-shared xrif-static)
    target_link_libraries(${library} PUBLIC Threads::Threads)
    target_include_directories(${library} PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include/xrif>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/xrif>)
    if(XRIF_HAVE_ZLIB)
        target_link_libraries(${library} PUBLIC ZLIB::ZLIB)
    endif()
    if(XRIF_HAVE_XZ)
        target_link_libraries(${library} PUBLIC LibLZMA::LibLZMA)
    endif()
    if(XRIF_HAVE_ZSTD)
        target_link_libraries(${library} PUBLIC ZSTD::ZSTD)
    endif()
    if(XRIF_HAVE_OPENMP)
        target_link_libraries(${library} PUBLIC xrif::OpenMP)
    else()
        target_compile_definitions(${library} PUBLIC XRIF_NO_OMP)
    endif()
endforeach()

install(TARGETS xrif-shared xrif-static EXPORT xrifTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES xrif.h ${PROJECT_BINARY_DIR}/include/xrif/xrif_config.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/xrif)
install(FILES lz4/lz4.h lz4/lz4hc.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/xrif/lz4)
install(FILES fastlz/fastlz.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/xrif/fastlz)
include(CMakePackageConfigHelpers)
configure_package_config_file(${PROJECT_SOURCE_DIR}/cmake/xrifConfig.cmake.in
    ${PROJECT_BINARY_DIR}/xrifConfig.cmake INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/xrif)
install(EXPORT xrifTargets NAMESPACE xrif:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/xrif)
install(FILES ${PROJECT_BINARY_DIR}/xrifConfig.cmake ${PROJECT_SOURCE_DIR}/cmake/FindZSTD.cmake ${PROJECT_SOURCE_DIR}/cmake/FindXZ.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/xrif)

# A header-only owner adds no C++ compiler or runtime requirement to the C targets.
foreach(linkage shared static)
    set(wrapper xrif-cpp-${linkage})
    add_library(${wrapper} INTERFACE)
    target_compile_features(${wrapper} INTERFACE cxx_std_17)
    target_link_libraries(${wrapper} INTERFACE xrif-${linkage})
    add_library(xrif::${wrapper} ALIAS ${wrapper})
    install(TARGETS ${wrapper} EXPORT xrifTargets)
endforeach()
install(FILES xrif.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/xrif)
