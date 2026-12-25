// Minimal example that consumes cpr through the C++20 module interface.
//
// Building this translation unit at all proves that `import cpr;` works: it only
// compiles if the 'cpr' module (and the 'std' module it depends on) were built
// and are importable. It does not perform a network request so it can run in CI
// without external connectivity.
#include <curl/curl.h>

#ifdef CPR_USE_BOOST_FILESYSTEM
#define BOOST_FILESYSTEM_VERSION 4
#include <boost/filesystem.hpp>
#elif __has_include(<filesystem>)
import std;
#else
#include <experimental/filesystem>
#endif

import cpr;

using cpr::ErrorCode;
using cpr::Session;
using cpr::Url;

int main() {
    // Exercise a handful of exported entities so the module interface is used.
    const Url url{"https://example.com"};
    const Session session;
    const cpr::fs::path path{"example.txt"};

    const cpr::ssl::SslCtxCallback callback{[](const std::shared_ptr<cpr::CurlHolder>&, void*, std::intptr_t) { return CURLE_OK; }};

    // Touch an exported enum and free function to confirm they are visible.
    const ErrorCode code = ErrorCode::OK;

    const bool ok = !cpr::to_string(code).empty() && !url.str().empty() && !path.empty() && !cpr::CPR_VERSION_STRING.empty() && static_cast<bool>(cpr::Ssl(callback).ssl_ctx_cb.callback);

    return ok ? 0 : 1;
}
