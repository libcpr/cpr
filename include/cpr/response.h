#ifndef CPR_RESPONSE_H
#define CPR_RESPONSE_H

#include "cpr/export.h"

/**
 * If we build cpr as C++20 module, we use 'import std;'.
 * So skip all other imports and declare them in 'cpr.cxx'.
 **/
#ifndef CPR_IMPORT_STD
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#endif

#include "cpr/cert_info.h"
#include "cpr/cookies.h"
#include "cpr/cprtypes.h"
#include "cpr/error.h"
#include "cpr/ssl_options.h"
#include "cpr/util.h"

namespace cpr {

EXPORT_CPR class MultiPerform;

EXPORT_CPR class Response {
  private:
    friend MultiPerform;
    std::shared_ptr<CurlHolder> curl_{nullptr};

  public:
    // Ignored here since libcurl uses a long for this.
    // NOLINTNEXTLINE(google-runtime-int)
    long status_code{};
    std::string text;
    Header header;
    Url url;
    double elapsed{};
    Cookies cookies;
    Error error;
    std::string raw_header;
    std::string status_line;
    std::string reason;
    cpr_off_t uploaded_bytes{};
    cpr_off_t downloaded_bytes{};
    // Ignored here since libcurl uses a long for this.
    // NOLINTNEXTLINE(google-runtime-int)
    long redirect_count{};
    std::string primary_ip;
    std::uint16_t primary_port{};

    Response() = default;
    Response(std::shared_ptr<CurlHolder> curl, std::string&& p_text, std::string&& p_header_string, Cookies&& p_cookies, Error&& p_error);
    [[nodiscard]] std::vector<CertInfo> GetCertInfos() const;
    Response(const Response& other) = default;
    Response(Response&& old) noexcept = default;
    ~Response() noexcept = default;

    Response& operator=(Response&& old) noexcept = default;
    Response& operator=(const Response& other) = default;
};

namespace priv {

/**
 * Creates the response of a request that got cancelled before it was sent. Its error is the one of a request cancelled in transit.
 **/
inline Response make_cancelled_response() {
    Response response;
    response.error.code = ErrorCode::ABORTED_BY_CALLBACK;
    return response;
}

} // namespace priv
} // namespace cpr

#endif
