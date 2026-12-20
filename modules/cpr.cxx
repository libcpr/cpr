// Primary module interface unit for cpr, built when CPR_BUILD_MODULES is ON.
//
// It turns the existing header-only public API into a C++20 module named 'cpr'.
//
// How it works:
//   1. The global module fragment (everything between 'module;' and
//      'export module cpr;') includes the non-modularizable third-party C headers
//      (libcurl) and, optionally, <boost/filesystem.hpp>. These must live here because
//      macros and C headers cannot cross a module boundary.
//   2. 'import std;' pulls in the whole C++ standard library as a module, so the
//      public headers skip their own standard includes (guarded by CPR_IMPORT_STD).
//   3. EXPORT_CPR is defined as 'export', so every entity tagged with EXPORT_CPR in
//      the public headers becomes part of this module's exported interface.
//   4. The public API is included inside 'extern "C++"' so the headers keep normal
//      C++ linkage while being attached to the module.

module;

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <curl/curl.h>
#include <curl/curlver.h>
#include <curl/system.h>
#include <sys/types.h>
#ifdef CPR_USE_BOOST_FILESYSTEM
#define BOOST_FILESYSTEM_VERSION 4
#include <boost/filesystem.hpp>
#elif !__has_include(<filesystem>) && __has_include("experimental/filesystem")
#include <experimental/filesystem>
#endif

export module cpr;

import std;

#define CPR_AS_MODULE 1
#define CPR_IMPORT_STD 1
#define EXPORT_CPR export

extern "C++" {
#include "cpr/cpr.h"
}
