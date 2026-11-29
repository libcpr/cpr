# Example consumer that uses cpr via `import cpr;`.
#
# It links against the cpr::module target and therefore only builds when the
# module is available. CI builds and runs it as an end-to-end check that the
# module interface actually compiles and imports, which is a stronger signal
# than looking for a library file on disk.
add_executable(cpr_module_example main.cpp)

target_compile_features(cpr_module_example PRIVATE cxx_std_23)
set_target_properties(cpr_module_example PROPERTIES
    # This target has no module interface units of its own but imports 'cpr',
    # so CMake must still scan it for module dependencies.
    CXX_SCAN_FOR_MODULES ON
    CXX_MODULE_STD ON
)
target_link_libraries(cpr_module_example PRIVATE cpr::module)
