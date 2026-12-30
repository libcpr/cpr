#ifndef CPR_API_H
#define CPR_API_H

#include "cpr/export.h"

/**
 * If we build cpr as C++20 module, we use 'import std;'.
 * So skip all other imports and declare them in 'cpr.cxx'.
 **/
#ifndef CPR_IMPORT_STD
#include <fstream>
#include <functional>
#include <future>
#include <utility>
#endif

#include "cpr/async.h"
#include "cpr/async_wrapper.h"
#include "cpr/cprtypes.h"
#include "cpr/multiperform.h"
#include "cpr/response.h"
#include "cpr/session.h"

namespace cpr {

EXPORT_CPR using AsyncResponse = AsyncWrapper<Response, true>;

/** HTTP methods supported by Request() and RequestAsync(), selected at compile time. */
EXPORT_CPR enum class HTTPMethod {
    kGet,
    kPost,
    kPut,
    kDelete,
    kPatch,
    kHead,
    kOptions
};

namespace priv {

template <bool processed_header, typename CurrentType>
void set_option_internal(Session& session, CurrentType&& current_option) {
    session.SetOption(std::forward<CurrentType>(current_option));
}

template <>
inline void set_option_internal<true, Header>(Session& session, Header&& current_option) {
    // Header option was already provided -> Update previous header
    session.UpdateHeader(std::forward<Header>(current_option));
}

template <bool processed_header, typename CurrentType, typename... Ts>
void set_option_internal(Session& session, CurrentType&& current_option, Ts&&... ts) {
    set_option_internal<processed_header, CurrentType>(session, std::forward<CurrentType>(current_option));

    if constexpr (std::is_same_v<CurrentType, Header>) {
        set_option_internal<true, Ts...>(session, std::forward<Ts>(ts)...);
    } else {
        set_option_internal<processed_header, Ts...>(session, std::forward<Ts>(ts)...);
    }
}

template <typename... Ts>
void set_option(Session& session, Ts&&... ts) {
    set_option_internal<false, Ts...>(session, std::forward<Ts>(ts)...);
}

// Idea: https://stackoverflow.com/a/19060157
template <typename Tuple, std::size_t... I>
void apply_set_option_internal(Session& session, Tuple&& t, std::index_sequence<I...>) {
    set_option(session, std::get<I>(std::forward<Tuple>(t))...);
}

// Idea: https://stackoverflow.com/a/19060157
template <typename Tuple>
void apply_set_option(Session& session, Tuple&& t) {
    using Indices = std::make_index_sequence<std::tuple_size<std::decay_t<Tuple>>::value>;
    apply_set_option_internal(session, std::forward<Tuple>(t), Indices());
}

template <typename T>
void setup_multiperform_internal(MultiPerform& multiperform, T&& t) {
    std::shared_ptr<Session> session = std::make_shared<Session>();
    apply_set_option(*session, t);
    multiperform.AddSession(session);
}

template <typename T, typename... Ts>
void setup_multiperform_internal(MultiPerform& multiperform, T&& t, Ts&&... ts) {
    std::shared_ptr<Session> session = std::make_shared<Session>();
    apply_set_option(*session, t);
    multiperform.AddSession(session);
    setup_multiperform_internal<Ts...>(multiperform, std::forward<Ts>(ts)...);
}

template <typename... Ts>
void setup_multiperform(MultiPerform& multiperform, Ts&&... ts) {
    setup_multiperform_internal<Ts...>(multiperform, std::forward<Ts>(ts)...);
}

using session_action_t = cpr::Response (cpr::Session::*)();

/**
 * Returns the session action performing a request with the given method.
 **/
template <HTTPMethod method>
constexpr session_action_t session_action() {
    if constexpr (method == HTTPMethod::kGet) {
        return &Session::Get;
    } else if constexpr (method == HTTPMethod::kPost) {
        return &Session::Post;
    } else if constexpr (method == HTTPMethod::kPut) {
        return &Session::Put;
    } else if constexpr (method == HTTPMethod::kDelete) {
        return &Session::Delete;
    } else if constexpr (method == HTTPMethod::kPatch) {
        return &Session::Patch;
    } else if constexpr (method == HTTPMethod::kHead) {
        return &Session::Head;
    } else if constexpr (method == HTTPMethod::kOptions) {
        return &Session::Options;
    } else {
        static_assert(method == HTTPMethod::kGet, "Unsupported HTTP method");
    }
}

/**
 * Performs action on a new session, aborting it once cancellation_state is true.
 **/
template <typename Action, typename... Ts>
Response perform_cancellable(const std::shared_ptr<std::atomic_bool>& cancellation_state, const Action& action, Ts&&... ts) {
    if (cancellation_state->load()) {
        return make_cancelled_response();
    }
    Session session;
    session.SetCancellationParam(cancellation_state);
    set_option(session, std::forward<Ts>(ts)...);
    return std::invoke(action, session);
}

/**
 * Performs SessionAction with the given options on the global thread pool.
 **/
template <session_action_t SessionAction, typename... Ts>
AsyncResponse submit_request(Ts... ts) {
    return submit_cancellable([](const std::shared_ptr<std::atomic_bool>& cancellation_state, Ts... ts_inner) { return perform_cancellable(cancellation_state, SessionAction, std::move(ts_inner)...); }, std::move(ts)...);
}

/**
 * Performs SessionAction with the given options on the global thread pool and passes the response to then, also if the request got cancelled.
 **/
template <session_action_t SessionAction, typename Then, typename... Ts>
auto submit_request_with_callback(Then then, Ts... ts) {
    return submit_cancellable([](const std::shared_ptr<std::atomic_bool>& cancellation_state, Then then_inner, Ts... ts_inner) { return then_inner(perform_cancellable(cancellation_state, SessionAction, std::move(ts_inner)...)); }, std::move(then), std::move(ts)...);
}

template <session_action_t SessionAction, typename T>
void setup_multiasync(std::vector<AsyncWrapper<Response, true>>& responses, T&& parameters) {
    std::shared_ptr<std::atomic_bool> cancellation_state = std::make_shared<std::atomic_bool>(false);

    std::function<Response(T)> execFn{[cancellation_state](T params) {
        if (cancellation_state->load()) {
            return Response{};
        }
        cpr::Session s{};
        s.SetCancellationParam(cancellation_state);
        apply_set_option(s, std::forward<T>(params));
        return std::invoke(SessionAction, s);
    }};
    responses.emplace_back(GlobalThreadPool::GetInstance()->Submit(std::move(execFn), std::forward<T>(parameters)), std::move(cancellation_state));
}

template <session_action_t SessionAction, typename T, typename... Ts>
void setup_multiasync(std::vector<AsyncWrapper<Response, true>>& responses, T&& head, Ts&&... tail) {
    setup_multiasync<SessionAction>(responses, std::forward<T>(head));
    if constexpr (sizeof...(Ts) > 0) {
        setup_multiasync<SessionAction>(responses, std::forward<Ts>(tail)...);
    }
}

} // namespace priv

/**
 * Performs an HTTP request using the method selected at compile time.
 * @tparam method HTTP method to perform.
 * @param ts Request options forwarded to the session, such as Url, Header, or Payload.
 * @return The completed response.
 */
EXPORT_CPR template <HTTPMethod method, typename... Ts>
Response Request(Ts&&... ts) {
    cpr::Session session;
    cpr::priv::set_option(session, std::forward<Ts>(ts)...);
    return std::invoke(priv::session_action<method>(), session);
}

/**
 * Submits a request using the method selected at compile time to the global thread pool.
 * Request options are copied or moved into the asynchronous task, as with GetAsync().
 * @tparam method HTTP method to perform.
 * @param ts Request options, such as Url, Header, or Payload.
 * @return An AsyncResponse whose get() waits for and returns the completed response.
 */
EXPORT_CPR template <HTTPMethod method, typename... Ts>
AsyncResponse RequestAsync(Ts... ts) {
    return priv::submit_request<priv::session_action<method>()>(std::move(ts)...);
}

// Get methods
EXPORT_CPR template <typename... Ts>
Response Get(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Get();
}

// Get async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse GetAsync(Ts... ts) {
    return priv::submit_request<&Session::Get>(std::move(ts)...);
}

// Get callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto GetCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Get>(std::move(then), std::move(ts)...);
}

// Post methods
EXPORT_CPR template <typename... Ts>
Response Post(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Post();
}

// Post async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse PostAsync(Ts... ts) {
    return priv::submit_request<&Session::Post>(std::move(ts)...);
}

// Post callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto PostCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Post>(std::move(then), std::move(ts)...);
}

// Put methods
EXPORT_CPR template <typename... Ts>
Response Put(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Put();
}

// Put async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse PutAsync(Ts... ts) {
    return priv::submit_request<&Session::Put>(std::move(ts)...);
}

// Put callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto PutCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Put>(std::move(then), std::move(ts)...);
}

// Head methods
EXPORT_CPR template <typename... Ts>
Response Head(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Head();
}

// Head async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse HeadAsync(Ts... ts) {
    return priv::submit_request<&Session::Head>(std::move(ts)...);
}

// Head callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto HeadCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Head>(std::move(then), std::move(ts)...);
}

// Delete methods
EXPORT_CPR template <typename... Ts>
Response Delete(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Delete();
}

// Delete async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse DeleteAsync(Ts... ts) {
    return priv::submit_request<&Session::Delete>(std::move(ts)...);
}

// Delete callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto DeleteCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Delete>(std::move(then), std::move(ts)...);
}

// Options methods
EXPORT_CPR template <typename... Ts>
Response Options(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Options();
}

// Options async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse OptionsAsync(Ts... ts) {
    return priv::submit_request<&Session::Options>(std::move(ts)...);
}

// Options callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto OptionsCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Options>(std::move(then), std::move(ts)...);
}

// Patch methods
EXPORT_CPR template <typename... Ts>
Response Patch(Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Patch();
}

// Patch async methods
EXPORT_CPR template <typename... Ts>
AsyncResponse PatchAsync(Ts... ts) {
    return priv::submit_request<&Session::Patch>(std::move(ts)...);
}

// Patch callback methods
EXPORT_CPR template <typename Then, typename... Ts>
// NOLINTNEXTLINE(fuchsia-trailing-return)
auto PatchCallback(Then then, Ts... ts) {
    return priv::submit_request_with_callback<&Session::Patch>(std::move(then), std::move(ts)...);
}

// Download methods
EXPORT_CPR template <typename... Ts>
Response Download(std::ofstream& file, Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Download(file);
}

// Download async method
EXPORT_CPR template <typename... Ts>
AsyncResponse DownloadAsync(fs::path local_path, Ts... ts) {
    std::shared_ptr<std::atomic_bool> cancellation_state = std::make_shared<std::atomic_bool>(false);
    std::future<Response> future = std::async(
            std::launch::async,
            [cancellation_state](fs::path local_path_, Ts... ts_) {
                const auto download = [&local_path_](Session& session) {
                    std::ofstream f(local_path_.c_str());
                    return session.Download(f);
                };
                return priv::perform_cancellable(cancellation_state, download, std::move(ts_)...);
            },
            std::move(local_path), std::move(ts)...);
    return AsyncResponse{std::move(future), std::move(cancellation_state), false};
}

// Download with user callback
EXPORT_CPR template <typename... Ts>
Response Download(const WriteCallback& write, Ts&&... ts) {
    Session session;
    priv::set_option(session, std::forward<Ts>(ts)...);
    return session.Download(write);
}

// Multi requests
EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiGet(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Get();
}

EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiDelete(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Delete();
}

EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiPut(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Put();
}

EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiHead(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Head();
}

EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiOptions(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Options();
}

EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiPatch(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Patch();
}

EXPORT_CPR template <typename... Ts>
std::vector<Response> MultiPost(Ts&&... ts) {
    MultiPerform multiperform;
    priv::setup_multiperform<Ts...>(multiperform, std::forward<Ts>(ts)...);
    return multiperform.Post();
}

EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiGetAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Get>(ret, std::forward<Ts>(ts)...);
    return ret;
}

EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiDeleteAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Delete>(ret, std::forward<Ts>(ts)...);
    return ret;
}

EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiHeadAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Head>(ret, std::forward<Ts>(ts)...);
    return ret;
}
EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiOptionsAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Options>(ret, std::forward<Ts>(ts)...);
    return ret;
}

EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiPatchAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Patch>(ret, std::forward<Ts>(ts)...);
    return ret;
}

EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiPostAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Post>(ret, std::forward<Ts>(ts)...);
    return ret;
}

EXPORT_CPR template <typename... Ts>
std::vector<AsyncWrapper<Response, true>> MultiPutAsync(Ts&&... ts) {
    std::vector<AsyncWrapper<Response, true>> ret{};
    priv::setup_multiasync<&cpr::Session::Put>(ret, std::forward<Ts>(ts)...);
    return ret;
}


} // namespace cpr

#endif
