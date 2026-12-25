# Repository Guidelines

## Project Structure

cpr is a C++ HTTP client library built on libcurl. Implementations live in `cpr/` and public headers in `include/cpr/`. Tests and local server helpers live in `test/`, with fixtures in `test/data/`. Build helpers are in `cmake/` and CI workflows in `.github/workflows/`.

## Build and Development

Use CMake 3.24 or newer and a C++17 compiler. From the repository root, configure, build, and run tests.

```sh
cmake -S . -B build -DCPR_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Add `-DCPR_USE_SYSTEM_CURL=ON` to use installed libcurl. Building bundled libpsl requires Meson.

## Coding Style

Keep library and test code compatible with C++17. Prefer idiomatic C++ over C-style constructs. Spell out concrete types wherever practical. Reserve `auto`, type erasure, and duck typing for cases that need them.

Follow `.clang-format` with four spaces per indent and attached braces. Match existing names such as `SetUrl` and `status_code`.

Add a Doxygen block above every new function, class, member, test, and other code entity. Use this format.

```cpp
/**
 * <content>
 **/
```

Add inline comments where they clarify non-obvious control flow or intent for people and LLMs.

## Pre-push Checks

Install clang-format, clang-tidy, and cppcheck. Run all three checks from the repository root before pushing code. Clang-format checks layout without editing files.

```sh
bash scripts/check_clang_format.sh cpr include/cpr test examples
clang-format --dry-run --Werror modules/cpr.cxx
```

On Linux, CMake runs clang-tidy during compilation using `.clang-tidy` and treats its warnings as errors.

```sh
CC=clang CXX=clang++ cmake -S . -B build/tidy -DCPR_ENABLE_LINTING=ON
cmake --build build/tidy --parallel
```

Use a separate test-free build for Cppcheck. Build serially because Cppcheck shares an analysis cache.

```sh
cmake -S . -B build/cppcheck -DCPR_ENABLE_CPPCHECK=ON \
  -DCPR_BUILD_TESTS=OFF -DCPR_BUILD_TESTS_SSL=OFF
cmake --build build/cppcheck --parallel 1
```

## C++ Module Support

Check module compatibility for new classes and features. Include new public headers as needed in `include/cpr/cpr.h` and export public declarations with `EXPORT_CPR` for `modules/cpr.cxx`. Verify both header-based usage and `import cpr;`. Use `examples/modules/` to check the module build. The optional `-DCPR_BUILD_MODULES=ON` build requires CMake 3.30 or newer and C++23 for `import std`.

## Testing

Add GoogleTest regressions to `test/*_tests.cpp` and reuse local server helpers. Register new suites with `add_cpr_test` in `test/CMakeLists.txt`. Run a focused suite with `ctest --test-dir build -R '^cpr_get_tests$' --output-on-failure`. Proxy tests are opt-in and require a proxy. Coverage is opt-in via `-DCPR_GENERATE_COVERAGE=ON`.

## Documentation

Check the relevant docs for every contribution. Open a separate documentation pull request whenever a change modifies existing behavior or adds behavior or features. Link it from the code pull request. [Published documentation](https://docs.libcpr.dev/) · [Documentation repository](https://github.com/libcpr/docs)

## Commits and Pull Requests

Use short, descriptive commit subjects. Merged subjects often end in a PR number. Open pull requests from a fork, describe the change and how you tested it, and link related issues.
