#include "cpr/curlholder.h"
#include "cpr/secure_string.h"
#include <cassert>
#include <cstddef>
#include <curl/curl.h>
#include <curl/easy.h>
#include <string_view>

namespace cpr {
CurlHolder::CurlHolder() {
    /**
     * Allow multithreaded access to CPR by locking curl_easy_init().
     * curl_easy_init() is not thread safe.
     * References:
     * https://curl.haxx.se/libcurl/c/curl_easy_init.html
     * https://curl.haxx.se/libcurl/c/threadsafe.html
     **/
    curl_easy_init_mutex_().lock();
    // NOLINTNEXTLINE (cppcoreguidelines-prefer-member-initializer) since we need it to happen inside the lock
    handle = curl_easy_init();
    curl_easy_init_mutex_().unlock();

    assert(handle);
}

CurlHolder::CurlHolder(CurlHolder&& old) noexcept : handle(old.handle), chunk(old.chunk), resolveCurlList(old.resolveCurlList), multipart(old.multipart), error(old.error) {
    // Avoid double free
    old.handle = nullptr;
    old.chunk = nullptr;
    old.resolveCurlList = nullptr;
    old.multipart = nullptr;
}

CurlHolder::~CurlHolder() {
    curl_slist_free_all(chunk);
    curl_slist_free_all(resolveCurlList);
    curl_mime_free(multipart);
    curl_easy_cleanup(handle);
}

CurlHolder& CurlHolder::operator=(CurlHolder&& old) noexcept {
    // Free the previous stuff
    curl_slist_free_all(chunk);
    curl_slist_free_all(resolveCurlList);
    curl_mime_free(multipart);
    curl_easy_cleanup(handle);

    // Move
    handle = old.handle;
    chunk = old.chunk;
    resolveCurlList = old.resolveCurlList;
    multipart = old.multipart;
    error = old.error;

    // Avoid double free
    old.handle = nullptr;
    old.chunk = nullptr;
    old.resolveCurlList = nullptr;
    old.multipart = nullptr;
    return *this;
}

util::SecureString CurlHolder::urlEncode(std::string_view s) const {
    assert(handle);
    // libcurl determines the length via strlen() in case it is 0, which would read past the end of the view.
    if (s.empty()) {
        return "";
    }
    char* output = curl_easy_escape(handle, s.data(), static_cast<int>(s.length()));
    if (output) {
        util::SecureString result = output;
        curl_free(output);
        return result;
    }
    return "";
}

util::SecureString CurlHolder::urlDecode(std::string_view s) const {
    assert(handle);
    // libcurl determines the length via strlen() in case it is 0, which would read past the end of the view.
    if (s.empty()) {
        return "";
    }
    int output_length = 0;
    char* output = curl_easy_unescape(handle, s.data(), static_cast<int>(s.length()), &output_length);
    if (output) {
        // Use the length, since the decoded string can contain null bytes.
        util::SecureString result(output, static_cast<size_t>(output_length));
        curl_free(output);
        return result;
    }
    return "";
}
} // namespace cpr
