cmake_minimum_required(VERSION 3.28)

# Apple Clang does not ship clang-scan-deps, which CMake requires for module
# dependency scanning.  Use LLVM clang (e.g. from Homebrew) instead.
if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
    message(FATAL_ERROR
        "Apple Clang does not support C++20 module dependency scanning.\n"
        "Use LLVM clang (e.g. 'brew install llvm') and pass "
        "-DCMAKE_CXX_COMPILER=$(brew --prefix llvm)/bin/clang++ to CMake.")
endif()

# Minimum compiler versions for building cpr as a module. The binding constraint
# is `import std` (the C++23 standard library module used by cpr.cxx), which needs
# a newer toolchain than plain module scanning:
#   - GCC 15: first release shipping the libstdc++ 'std' module. GCC 14 can scan
#     modules but cannot provide `import std`.
#   - Clang 18: first release with a usable libc++ 'std' module.
#   - MSVC 19.36 (VS 2022 17.6): first toolset shipping the std module sources.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND
    CMAKE_CXX_COMPILER_VERSION VERSION_LESS "15")
    message(FATAL_ERROR
        "Building cpr as a module requires GCC 15 or later for `import std` "
        "(found ${CMAKE_CXX_COMPILER_VERSION}).")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND
    CMAKE_CXX_COMPILER_VERSION VERSION_LESS "18")
    message(FATAL_ERROR
        "Building cpr as a module requires Clang 18 or later for `import std` "
        "(found ${CMAKE_CXX_COMPILER_VERSION}).")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND
    CMAKE_CXX_COMPILER_VERSION VERSION_LESS "19.36")
    message(FATAL_ERROR
        "Building cpr as a module requires MSVC 19.36 (VS 2022 17.6) or later "
        "for `import std` (found ${CMAKE_CXX_COMPILER_VERSION}).")
endif()

set(CMAKE_CXX_SCAN_FOR_MODULES ON)

add_library(cpr_module)
add_library(cpr::module ALIAS cpr_module)

target_sources(cpr_module
    PUBLIC
    FILE_SET CXX_MODULES FILES
    cpr.cxx
)

target_compile_features(cpr_module PUBLIC cxx_std_23)
set_target_properties(cpr_module PROPERTIES
    CXX_MODULE_STD ON
    # In-tree consumers use the alias cpr::module. Without EXPORT_NAME the
    # installed package would export it as cpr::cpr_module instead. Setting
    # EXPORT_NAME to 'module' makes the installed target cpr::module too, so
    # the name is identical whether cpr is used in-tree or via find_package.
    EXPORT_NAME module
)

target_include_directories(cpr_module PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(cpr_module PUBLIC cpr::cpr)

# Installation
if(CPR_ENABLE_INSTALL)
    install(TARGETS cpr_module
        EXPORT cprModuleTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        FILE_SET CXX_MODULES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/module
    )
    install(EXPORT cprModuleTargets
        NAMESPACE cpr::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cpr
    )
endif()
