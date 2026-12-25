#ifndef CPR_COOKIES_H
#define CPR_COOKIES_H

#include "cpr/export.h"

/**
 * If we build cpr as C++20 module, we use 'import std;'.
 * So skip all other imports and declare them in 'cpr.cxx'.
 **/
#ifndef CPR_IMPORT_STD
#include <chrono>
#include <initializer_list>
#include <string>
#include <vector>
#endif

#include "cpr/curlholder.h"

namespace cpr {
/**
 * EXPIRES_STRING_SIZE is an explicitly static and const variable that could be only accessed within the same namespace and is immutable.
 * To be used for "std::array", the expression must have a constant value, so EXPIRES_STRING_SIZE must be a const value.
 **/
EXPORT_CPR inline const std::size_t EXPIRES_STRING_SIZE = 100;

EXPORT_CPR class Cookie {
  public:
    Cookie() = default;
    /**
     * @brief Constructs a cookie with HttpOnly unset.
     * @param name Cookie name.
     * @param value Cookie value.
     * @param domain Cookie domain.
     * @param p_isIncludingSubdomains Whether the cookie covers subdomains.
     * @param path Cookie path.
     * @param p_isHttpsOnly Whether the Secure attribute is set.
     * @param expires Expiration time. The Unix epoch represents a session cookie.
     */
    Cookie(const std::string& name, const std::string& value, const std::string& domain = "", bool p_isIncludingSubdomains = false, const std::string& path = "/", bool p_isHttpsOnly = false, std::chrono::system_clock::time_point expires = std::chrono::system_clock::from_time_t(0)) : Cookie(name, value, domain, p_isIncludingSubdomains, path, p_isHttpsOnly, expires, false) {}
    /**
     * @brief Constructs a cookie with explicit Secure and HttpOnly settings.
     * @param name Cookie name.
     * @param value Cookie value.
     * @param domain Cookie domain.
     * @param p_isIncludingSubdomains Whether the cookie covers subdomains.
     * @param path Cookie path.
     * @param p_isHttpsOnly Whether the Secure attribute is set.
     * @param expires Expiration time. The Unix epoch represents a session cookie.
     * @param p_isHttpOnly Whether the HttpOnly attribute is set.
     */
    Cookie(const std::string& name, const std::string& value, const std::string& domain, bool p_isIncludingSubdomains, const std::string& path, bool p_isHttpsOnly, std::chrono::system_clock::time_point expires, bool p_isHttpOnly) : name_{name}, value_{value}, domain_{domain}, includeSubdomains_{p_isIncludingSubdomains}, path_{path}, httpsOnly_{p_isHttpsOnly}, httpOnly_{p_isHttpOnly}, expires_{expires} {}
    /**
     * @return The cookie domain, including any leading dot present in libcurl's domain field.
     */
    [[nodiscard]] const std::string& GetDomain() const;
    [[nodiscard]] bool IsIncludingSubdomains() const;
    [[nodiscard]] const std::string& GetPath() const;
    /// @return Whether the Secure attribute restricts the cookie to secure transport.
    [[nodiscard]] bool IsHttpsOnly() const;
    /// @return Whether the HttpOnly attribute restricts access through browser scripting APIs.
    [[nodiscard]] bool IsHttpOnly() const;
    [[nodiscard]] std::chrono::system_clock::time_point GetExpires() const;
    [[nodiscard]] std::string GetExpiresString() const;
    [[nodiscard]] const std::string& GetName() const;
    [[nodiscard]] const std::string& GetValue() const;

  private:
    std::string name_;
    std::string value_;
    std::string domain_;
    bool includeSubdomains_{};
    std::string path_;
    bool httpsOnly_{};
    bool httpOnly_{};
    /**
     * TODO: Update the implementation using `std::chrono::utc_clock` of C++20
     **/
    std::chrono::system_clock::time_point expires_;
};

EXPORT_CPR class Cookies {
  public:
    /**
     * Should we URL-encode cookies when making a request.
     * Based on RFC6265, it is recommended but not mandatory to encode cookies.
     *
     * -------
     * To maximize compatibility with user agents, servers that wish to
     * store arbitrary data in a cookie-value SHOULD encode that data, for
     * example, using Base64 [RFC4648].
     * -------
     * Source: RFC6265 (https://www.ietf.org/rfc/rfc6265.txt)
     **/
    bool encode{true};

    Cookies(bool p_encode = true) : encode{p_encode} {}
    Cookies(const std::initializer_list<cpr::Cookie>& cookies, bool p_encode = true) : encode{p_encode}, cookies_{cookies} {}
    Cookies(const cpr::Cookie& cookie, bool p_encode = true) : encode{p_encode}, cookies_{cookie} {}

    cpr::Cookie& operator[](size_t pos);
    cpr::Cookie& operator[](const std::string& key);
    [[nodiscard]] std::string GetEncoded(const CurlHolder& holder) const;

    using iterator = std::vector<cpr::Cookie>::iterator;
    using const_iterator = std::vector<cpr::Cookie>::const_iterator;

    iterator begin();
    iterator end();
    [[nodiscard]] const_iterator begin() const;
    [[nodiscard]] const_iterator end() const;
    [[nodiscard]] const_iterator cbegin() const;
    [[nodiscard]] const_iterator cend() const;
    void emplace_back(const Cookie& str);
    [[nodiscard]] bool empty() const;
    void push_back(const Cookie& str);
    void pop_back();

  private:
    std::vector<cpr::Cookie> cookies_;
};
} // namespace cpr

#endif
