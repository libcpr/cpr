#ifndef CPR_CALLBACK_H
#define CPR_CALLBACK_H

#include "cpr/export.h"

/**
 * If we build cpr as C++20 module, we use 'import std;'.
 * So skip all other imports and declare them in 'cpr.cxx'.
 **/
#ifndef CPR_IMPORT_STD
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#endif

#include "cprtypes.h"
#include "curlholder.h"

namespace cpr {

EXPORT_CPR class ReadCallback {
  public:
    ReadCallback() = default;
    ReadCallback(std::function<bool(char* buffer, size_t& size, intptr_t userdata)> p_callback, intptr_t p_userdata = 0) : userdata(p_userdata), size{-1}, callback{std::move(p_callback)} {}
    ReadCallback(cpr_off_t p_size, std::function<bool(char* buffer, size_t& size, intptr_t userdata)> p_callback, intptr_t p_userdata = 0) : userdata(p_userdata), size{p_size}, callback{std::move(p_callback)} {}
    bool operator()(char* buffer, size_t& buffer_size) const {
        if (!callback) {
            return true;
        }
        return callback(buffer, buffer_size, userdata);
    }

    intptr_t userdata{};
    cpr_off_t size{};
    std::function<bool(char* buffer, size_t& size, intptr_t userdata)> callback;
};

EXPORT_CPR class HeaderCallback {
  public:
    HeaderCallback() = default;
    HeaderCallback(std::function<bool(std::string_view header, intptr_t userdata)> p_callback, intptr_t p_userdata = 0) : userdata(p_userdata), callback(std::move(p_callback)) {}
    bool operator()(std::string_view header) const {
        if (!callback) {
            return true;
        }
        return callback(header, userdata);
    }

    intptr_t userdata{};
    std::function<bool(std::string_view header, intptr_t userdata)> callback;
};

EXPORT_CPR class WriteCallback {
  public:
    WriteCallback() = default;
    WriteCallback(std::function<bool(std::string_view data, intptr_t userdata)> p_callback, intptr_t p_userdata = 0) : userdata(p_userdata), callback(std::move(p_callback)) {}
    bool operator()(std::string_view data) const {
        if (!callback) {
            return true;
        }
        return callback(data, userdata);
    }

    intptr_t userdata{};
    std::function<bool(std::string_view data, intptr_t userdata)> callback;
};

EXPORT_CPR class ProgressCallback {
  public:
    ProgressCallback() = default;
    ProgressCallback(std::function<bool(cpr_pf_arg_t downloadTotal, cpr_pf_arg_t downloadNow, cpr_pf_arg_t uploadTotal, cpr_pf_arg_t uploadNow, intptr_t userdata)> p_callback, intptr_t p_userdata = 0) : userdata(p_userdata), callback(std::move(p_callback)) {}
    bool operator()(cpr_pf_arg_t downloadTotal, cpr_pf_arg_t downloadNow, cpr_pf_arg_t uploadTotal, cpr_pf_arg_t uploadNow) const {
        if (!callback) {
            return true;
        }
        return callback(downloadTotal, downloadNow, uploadTotal, uploadNow, userdata);
    }

    intptr_t userdata{};
    std::function<bool(cpr_pf_arg_t downloadTotal, cpr_pf_arg_t downloadNow, cpr_pf_arg_t uploadTotal, cpr_pf_arg_t uploadNow, intptr_t userdata)> callback;
};

EXPORT_CPR class DebugCallback {
  public:
    enum class InfoType : uint8_t {
        TEXT = 0,
        HEADER_IN = 1,
        HEADER_OUT = 2,
        DATA_IN = 3,
        DATA_OUT = 4,
        SSL_DATA_IN = 5,
        SSL_DATA_OUT = 6,
    };
    DebugCallback() = default;
    DebugCallback(std::function<void(InfoType type, std::string_view data, intptr_t userdata)> p_callback, intptr_t p_userdata = 0) : userdata(p_userdata), callback(std::move(p_callback)) {}
    void operator()(InfoType type, std::string_view data) const {
        if (!callback) {
            return;
        }
        callback(type, data, userdata);
    }

    intptr_t userdata{};
    std::function<void(InfoType type, std::string_view data, intptr_t userdata)> callback;
};

/**
 * Functor class for progress functions that will be used in cancellable requests.
 */
EXPORT_CPR class CancellationCallback {
  public:
    CancellationCallback() = default;
    explicit CancellationCallback(std::shared_ptr<std::atomic_bool>&& cs) : cancellation_state{std::move(cs)} {}

    CancellationCallback(std::shared_ptr<std::atomic_bool>&& cs, ProgressCallback& u_cb) : cancellation_state{std::move(cs)}, user_cb{std::reference_wrapper{u_cb}} {}

    bool operator()(cpr_pf_arg_t dltotal, cpr_pf_arg_t dlnow, cpr_pf_arg_t ultotal, cpr_pf_arg_t ulnow) const;

    void SetProgressCallback(ProgressCallback& u_cb);

    /**
     * Sets the state that cancels every request of the session.
     **/
    void SetCancellationState(std::shared_ptr<std::atomic_bool> cs);

    /**
     * Sets the state that cancels only the current request. Pass nullptr once the request is done.
     **/
    void SetRequestCancellationState(std::shared_ptr<std::atomic_bool> cs);

  private:
    std::shared_ptr<std::atomic_bool> cancellation_state{nullptr};
    std::shared_ptr<std::atomic_bool> request_cancellation_state{nullptr};
    std::optional<std::reference_wrapper<ProgressCallback>> user_cb;
};


namespace ssl {

/**
 * Runs after libcurl applies its TLS options and before the handshake.
 * The backend-specific TLS context is valid only for the duration of the callback.
 **/
EXPORT_CPR class SslCtxCallback {
  public:
    /**
     * Creates an empty callback.
     **/
    SslCtxCallback() = default;

    /**
     * Registers a callable and an optional user-defined value.
     **/
    explicit SslCtxCallback(std::function<CURLcode(const std::shared_ptr<CurlHolder>&, void*, intptr_t)> p_callback, intptr_t p_userdata = 0) : callback(std::move(p_callback)), userdata(p_userdata) {}

    /**
     * Returns CURLE_OK to continue or a libcurl error to abort the transfer.
     **/
    std::function<CURLcode(const std::shared_ptr<CurlHolder>&, void*, intptr_t)> callback;

    /**
     * Value forwarded to each invocation.
     **/
    intptr_t userdata{};
};

} // namespace ssl
} // namespace cpr

#endif
