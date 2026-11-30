// Minimal example that consumes cpr through the C++20 module interface.
//
// Building this translation unit at all proves that `import cpr;` works: it only
// compiles if the 'cpr' module (and the 'std' module it depends on) were built
// and are importable. It does not perform a network request so it can run in CI
// without external connectivity.
import cpr;

using cpr::ErrorCode;
using cpr::Session;
using cpr::Url;

int main() {
    // Exercise a handful of exported entities so the module interface is used.
    const Url url{"https://example.com"};
    const Session session;

    // Touch an exported enum and free function to confirm they are visible.
    const ErrorCode code = ErrorCode::OK;

    // Use only member functions here so the example does not need `import std;`
    // for the std-defined comparison operators.
    const bool ok = !cpr::to_string(code).empty() && !url.str().empty() && !cpr::CPR_VERSION_STRING.empty();

    return ok ? 0 : 1;
}
