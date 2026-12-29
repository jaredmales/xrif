# CMake 3.12 and 3.13 find liblzma without defining its imported target.
find_package(LibLZMA QUIET)
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(XZ REQUIRED_VARS LIBLZMA_FOUND)
if(XZ_FOUND AND NOT TARGET LibLZMA::LibLZMA)
    add_library(LibLZMA::LibLZMA INTERFACE IMPORTED)
    set_target_properties(LibLZMA::LibLZMA PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${LIBLZMA_INCLUDE_DIRS}"
        INTERFACE_LINK_LIBRARIES "${LIBLZMA_LIBRARIES}")
endif()
