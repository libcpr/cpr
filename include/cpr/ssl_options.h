#ifndef CPR_SSL_OPTIONS_H
#define CPR_SSL_OPTIONS_H

#include "cpr/export.h"

/**
 * If we build cpr as C++20 module, we use 'import std;'.
 * So skip all other imports and declare them in 'cpr.cxx'.
 **/
#ifndef CPR_IMPORT_STD
#include <string>
#include <utility>
#endif

#include "cpr/callback.h"
#include "cpr/filesystem.h"
#include "cpr/util.h"
#include <curl/curl.h>

#ifndef SUPPORT_ALPN
#define SUPPORT_ALPN LIBCURL_VERSION_NUM >= 0x072400 // 7.36.0
#endif
#ifndef SUPPORT_NPN
#define SUPPORT_NPN LIBCURL_VERSION_NUM >= 0x072400 && LIBCURL_VERSION_NUM < 0x075600 // 7.36.0 - 7.85.0
#endif

#ifndef SUPPORT_SSLv2
#define SUPPORT_SSLv2 LIBCURL_VERSION_NUM <= 0x071300 // 7.19.0
#endif
#ifndef SUPPORT_SSLv3
#define SUPPORT_SSLv3 LIBCURL_VERSION_NUM <= 0x072700 // 7.39.0
#endif
#ifndef SUPPORT_TLSv1_0
#define SUPPORT_TLSv1_0 LIBCURL_VERSION_NUM >= 0x072200 // 7.34.0
#endif
#ifndef SUPPORT_TLSv1_1
#define SUPPORT_TLSv1_1 LIBCURL_VERSION_NUM >= 0x072200 // 7.34.0
#endif
#ifndef SUPPORT_TLSv1_2
#define SUPPORT_TLSv1_2 LIBCURL_VERSION_NUM >= 0x072200 // 7.34.0
#endif
#ifndef SUPPORT_TLSv1_3
#define SUPPORT_TLSv1_3 LIBCURL_VERSION_NUM >= 0x073400 // 7.52.0
#endif
#ifndef SUPPORT_MAX_TLS_VERSION
#define SUPPORT_MAX_TLS_VERSION LIBCURL_VERSION_NUM >= 0x073600 // 7.54.0
#endif
#ifndef SUPPORT_MAX_TLSv1_1
#define SUPPORT_MAX_TLSv1_1 LIBCURL_VERSION_NUM >= 0x073600 // 7.54.0
#endif
#ifndef SUPPORT_MAX_TLSv1_2
#define SUPPORT_MAX_TLSv1_2 LIBCURL_VERSION_NUM >= 0x073600 // 7.54.0
#endif
#ifndef SUPPORT_MAX_TLSv1_3
#define SUPPORT_MAX_TLSv1_3 LIBCURL_VERSION_NUM >= 0x073600 // 7.54.0
#endif
#ifndef SUPPORT_TLSv13_CIPHERS
#define SUPPORT_TLSv13_CIPHERS LIBCURL_VERSION_NUM >= 0x073D00 // 7.61.0
#endif
#ifndef SUPPORT_SESSIONID_CACHE
#define SUPPORT_SESSIONID_CACHE LIBCURL_VERSION_NUM >= 0x071000 // 7.16.0
#endif
#ifndef SUPPORT_SSL_FALSESTART
#define SUPPORT_SSL_FALSESTART LIBCURL_VERSION_NUM >= 0x072A00 // 7.42.0
#endif
#ifndef SUPPORT_SSL_NO_REVOKE
#define SUPPORT_SSL_NO_REVOKE LIBCURL_VERSION_NUM >= 0x072C00 // 7.44.0
#endif
#ifndef SUPPORT_CURLOPT_SSLKEY_BLOB
#define SUPPORT_CURLOPT_SSLKEY_BLOB LIBCURL_VERSION_NUM >= 0x074700 // 7.71.0
#endif
#ifndef SUPPORT_CURLOPT_SSL_CTX_FUNCTION
#define SUPPORT_CURLOPT_SSL_CTX_FUNCTION LIBCURL_VERSION_NUM >= 0x070B00 // 7.11.0
#endif
#ifndef SUPPORT_CURLOPT_CAINFO_BLOB
#define SUPPORT_CURLOPT_CAINFO_BLOB LIBCURL_VERSION_NUM >= 0x074D00 // 7.77.0
#endif
#ifndef SUPPORT_CURLOPT_SSLCERT_BLOB
#define SUPPORT_CURLOPT_SSLCERT_BLOB LIBCURL_VERSION_NUM >= 0x074700 // 7.71.0
#endif

namespace cpr {

EXPORT_CPR class VerifySsl {
  public:
    VerifySsl() = default;
    VerifySsl(bool p_verify) : verify(p_verify) {}

    explicit operator bool() const {
        return verify;
    }

    bool verify = true;
};

namespace ssl {

// set SSL client certificate
EXPORT_CPR class CertFile {
  public:
    CertFile(fs::path&& p_filename) : filename(std::move(p_filename)) {}

    virtual ~CertFile() = default;

    const fs::path filename;

    [[nodiscard]] virtual const char* GetCertType() const {
        return "PEM";
    }
};

EXPORT_CPR using PemCert = CertFile;

EXPORT_CPR class DerCert : public CertFile {
  public:
    DerCert(fs::path&& p_filename) : CertFile(std::move(p_filename)) {}

    ~DerCert() override = default;

    [[nodiscard]] const char* GetCertType() const override {
        return "DER";
    }
};


#if SUPPORT_CURLOPT_SSLCERT_BLOB
EXPORT_CPR class CertBlob {
  public:
    CertBlob(std::string&& p_blob) : blob(std::move(p_blob)) {}

    virtual ~CertBlob() = default;

    std::string blob;

    [[nodiscard]] virtual const char* GetCertType() const {
        return "PEM";
    }
};

EXPORT_CPR using PemBlob = CertBlob;

EXPORT_CPR class DerBlob : public CertBlob {
  public:
    template <typename BlobType>
    // NOLINTNEXTLINE(bugprone-forwarding-reference-overload)
    DerBlob(BlobType&& p_blob) : CertBlob(std::forward<BlobType>(p_blob)) {}

    ~DerBlob() override = default;

    [[nodiscard]] const char* GetCertType() const override {
        return "DER";
    }
};
#endif

// specify private keyfile for TLS and SSL client cert
EXPORT_CPR class KeyFile {
  public:
    KeyFile(fs::path&& p_filename) : filename(std::move(p_filename)) {}

    template <typename FileType, typename PassType>
    KeyFile(FileType&& p_filename, PassType p_password) : filename(std::forward<FileType>(p_filename)), password(std::move(p_password)) {}

    virtual ~KeyFile() = default;

    fs::path filename;
    util::SecureString password;

    [[nodiscard]] virtual const char* GetKeyType() const {
        return "PEM";
    }
};

#if SUPPORT_CURLOPT_SSLKEY_BLOB
EXPORT_CPR class KeyBlob {
  public:
    KeyBlob(std::string&& p_blob) : blob(std::move(p_blob)) {}

    template <typename BlobType, typename PassType>
    KeyBlob(BlobType&& p_blob, PassType p_password) : blob(std::forward<BlobType>(p_blob)), password(std::move(p_password)) {}

    virtual ~KeyBlob() = default;

    std::string blob;
    util::SecureString password;

    [[nodiscard]] virtual const char* GetKeyType() const {
        return "PEM";
    }
};
#endif

EXPORT_CPR using PemKey = KeyFile;

EXPORT_CPR class DerKey : public KeyFile {
  public:
    DerKey(fs::path&& p_filename) : KeyFile(std::move(p_filename)) {}

    template <typename FileType, typename PassType>
    DerKey(FileType&& p_filename, PassType p_password) : KeyFile(std::forward<FileType>(p_filename), std::move(p_password)) {}

    ~DerKey() override = default;

    [[nodiscard]] const char* GetKeyType() const override {
        return "DER";
    }
};

EXPORT_CPR class PinnedPublicKey {
  public:
    PinnedPublicKey(std::string&& p_pinned_public_key) : pinned_public_key(std::move(p_pinned_public_key)) {}

    const std::string pinned_public_key;
};

#if SUPPORT_ALPN
// This option enables/disables ALPN in the SSL handshake (if the SSL backend libcurl is built to
// use supports it), which can be used to negotiate http2.
EXPORT_CPR class ALPN {
  public:
    ALPN() = default;
    ALPN(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = true;
};
#endif // SUPPORT_ALPN

#if SUPPORT_NPN
//  This option enables/disables NPN in the SSL handshake (if the SSL backend libcurl is built to
//  use supports it), which can be used to negotiate http2.
EXPORT_CPR class NPN {
  public:
    NPN() = default;
    NPN(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = true;
};
#endif // SUPPORT_NPN

// This option determines whether libcurl verifies that the server cert is for the server it is
// known as.
EXPORT_CPR class VerifyHost {
  public:
    VerifyHost() = default;
    VerifyHost(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = true;
};

// This option determines whether libcurl verifies the authenticity of the peer's certificate.
EXPORT_CPR class VerifyPeer {
  public:
    VerifyPeer() = default;
    VerifyPeer(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = true;
};

// This option determines whether libcurl verifies the status of the server cert using the
// "Certificate Status Request" TLS extension (aka. OCSP stapling).
EXPORT_CPR class VerifyStatus {
  public:
    VerifyStatus(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = false;
};

// TLS v1.0 or later
EXPORT_CPR struct TLSv1 {};
#if SUPPORT_SSLv2
// SSL v2 (but not SSLv3)
EXPORT_CPR struct SSLv2 {};
#endif
#if SUPPORT_SSLv3
// SSL v3 (but not SSLv2)
EXPORT_CPR struct SSLv3 {};
#endif
#if SUPPORT_TLSv1_0
// TLS v1.0 or later (Added in 7.34.0)
EXPORT_CPR struct TLSv1_0 {};
#endif
#if SUPPORT_TLSv1_1
// TLS v1.1 or later (Added in 7.34.0)
EXPORT_CPR struct TLSv1_1 {};
#endif
#if SUPPORT_TLSv1_2
// TLS v1.2 or later (Added in 7.34.0)
EXPORT_CPR struct TLSv1_2 {};
#endif
#if SUPPORT_TLSv1_3
// TLS v1.3 or later (Added in 7.52.0)
EXPORT_CPR struct TLSv1_3 {};
#endif
#if SUPPORT_MAX_TLS_VERSION
// The flag defines the maximum supported TLS version by libcurl, or the default value from the SSL
// library is used.
EXPORT_CPR struct MaxTLSVersion {};
#endif
#if SUPPORT_MAX_TLSv1_0
// The flag defines maximum supported TLS version as TLSv1.0. (Added in 7.54.0)
EXPORT_CPR struct MaxTLSv1_0 {};
#endif
#if SUPPORT_MAX_TLSv1_1
// The flag defines maximum supported TLS version as TLSv1.1. (Added in 7.54.0)
EXPORT_CPR struct MaxTLSv1_1 {};
#endif
#if SUPPORT_MAX_TLSv1_2
// The flag defines maximum supported TLS version as TLSv1.2. (Added in 7.54.0)
EXPORT_CPR struct MaxTLSv1_2 {};
#endif
#if SUPPORT_MAX_TLSv1_3
// The flag defines maximum supported TLS version as TLSv1.3. (Added in 7.54.0)
EXPORT_CPR struct MaxTLSv1_3 {};
#endif

// path to Certificate Authority (CA) bundle
EXPORT_CPR class CaInfo {
  public:
    CaInfo(fs::path&& p_filename) : filename(std::move(p_filename)) {}

    fs::path filename;
};

#if SUPPORT_CURLOPT_CAINFO_BLOB
// Certificate Authority (CA) bundle as blob
EXPORT_CPR class CaInfoBlob {
  public:
    CaInfoBlob(std::string&& p_blob) : blob(std::move(p_blob)) {}

    std::string blob;
};
#endif

// specify directory holding CA certificates
EXPORT_CPR class CaPath {
  public:
    CaPath(fs::path&& p_filename) : filename(std::move(p_filename)) {}

    fs::path filename;
};

#if SUPPORT_CURLOPT_SSL_CTX_FUNCTION
EXPORT_CPR class CaBuffer {
  public:
    CaBuffer(std::string&& p_buffer) : buffer(std::move(p_buffer)) {}

    const std::string buffer;
};
#endif

// specify a Certificate Revocation List file
EXPORT_CPR class Crl {
  public:
    Crl(fs::path&& p_filename) : filename(std::move(p_filename)) {}

    fs::path filename;
};

// specify ciphers to use for TLS
EXPORT_CPR class Ciphers {
  public:
    Ciphers(std::string&& p_ciphers) : ciphers(std::move(p_ciphers)) {}

    std::string ciphers;
};

#if SUPPORT_TLSv13_CIPHERS
// specify ciphers suites to use for TLS 1.3
EXPORT_CPR class TLS13_Ciphers {
  public:
    TLS13_Ciphers(std::string&& p_ciphers) : ciphers(std::move(p_ciphers)) {}

    std::string ciphers;
};
#endif

#if SUPPORT_SESSIONID_CACHE
// enable/disable use of the SSL session-ID cache
EXPORT_CPR class SessionIdCache {
  public:
    SessionIdCache() = default;
    SessionIdCache(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = true;
};
#endif

#if SUPPORT_SSL_FALSESTART
EXPORT_CPR class SslFastStart {
  public:
    SslFastStart() = default;
    SslFastStart(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = false;
};
#endif

EXPORT_CPR class NoRevoke {
  public:
    NoRevoke() = default;
    NoRevoke(bool p_enabled) : enabled(p_enabled) {}

    explicit operator bool() const {
        return enabled;
    }

    bool enabled = false;
};

} // namespace ssl

EXPORT_CPR struct SslOptions {
    // We don't use fs::path here, as this leads to problems using windows
    std::string cert_file;
#if SUPPORT_CURLOPT_SSLCERT_BLOB
    util::SecureString cert_blob;
#endif
    std::string cert_type;
    // We don't use fs::path here, as this leads to problems using windows
    std::string key_file;
#if SUPPORT_CURLOPT_SSLKEY_BLOB
    util::SecureString key_blob;
#endif
    std::string key_type;
    util::SecureString key_pass;
    std::string pinned_public_key;
#if SUPPORT_ALPN
    bool enable_alpn = true;
#endif // SUPPORT_ALPN
#if SUPPORT_NPN
    bool enable_npn = true;
#endif // SUPPORT_ALPN
    bool verify_host = true;
    bool verify_peer = true;
    bool verify_status = false;
    int ssl_version = CURL_SSLVERSION_DEFAULT;
#if SUPPORT_SSL_NO_REVOKE
    bool ssl_no_revoke = false;
#endif
#if SUPPORT_MAX_TLS_VERSION
    int max_version = CURL_SSLVERSION_MAX_DEFAULT;
#endif
    // We don't use fs::path here, as this leads to problems using windows
    std::string ca_info;
#if SUPPORT_CURLOPT_CAINFO_BLOB
    std::string ca_info_blob;
#endif
    // We don't use fs::path here, as this leads to problems using windows
    std::string ca_path;
#if SUPPORT_CURLOPT_SSL_CTX_FUNCTION
    std::string ca_buffer;
#endif
    // We don't use fs::path here, as this leads to problems using windows
    std::string crl_file;
    std::string ciphers;
#if SUPPORT_TLSv13_CIPHERS
    std::string tls13_ciphers;
#endif
#if SUPPORT_SESSIONID_CACHE
    bool session_id_cache = true;
#endif

#if SUPPORT_CURLOPT_SSL_CTX_FUNCTION
    /**
     * Optional callback invoked before the TLS handshake.
     **/
    ssl::SslCtxCallback ssl_ctx_cb;
#endif

    void SetOption(const ssl::CertFile& opt) {
        cert_file = opt.filename.string();
        cert_type = opt.GetCertType();
    }
#if SUPPORT_CURLOPT_SSLCERT_BLOB
    void SetOption(const ssl::CertBlob& opt) {
        cert_blob = opt.blob;
        cert_type = opt.GetCertType();
    }
#endif
    void SetOption(const ssl::KeyFile& opt) {
        key_file = opt.filename.string();
        key_type = opt.GetKeyType();
        key_pass = opt.password;
    }
#if SUPPORT_CURLOPT_SSLKEY_BLOB
    void SetOption(const ssl::KeyBlob& opt) {
        key_blob = opt.blob;
        key_type = opt.GetKeyType();
        key_pass = opt.password;
    }
#endif
    void SetOption(const ssl::PinnedPublicKey& opt) {
        pinned_public_key = opt.pinned_public_key;
    }

#if SUPPORT_ALPN
    void SetOption(const ssl::ALPN& opt) {
        enable_alpn = opt.enabled;
    }
#endif // SUPPORT_ALPN
#if SUPPORT_NPN
    void SetOption(const ssl::NPN& opt) {
        enable_npn = opt.enabled;
    }
#endif // SUPPORT_NPN
    void SetOption(const ssl::VerifyHost& opt) {
        verify_host = opt.enabled;
    }
    void SetOption(const ssl::VerifyPeer& opt) {
        verify_peer = opt.enabled;
    }
    void SetOption(const ssl::VerifyStatus& opt) {
        verify_status = opt.enabled;
    }
    void SetOption(const ssl::TLSv1& /*opt*/) {
        ssl_version = CURL_SSLVERSION_TLSv1;
    }
#if SUPPORT_SSL_NO_REVOKE
    void SetOption(const ssl::NoRevoke& opt) {
        ssl_no_revoke = opt.enabled;
    }
#endif
#if SUPPORT_SSLv2
    void SetOption(const ssl::SSLv2& /*opt*/) {
        ssl_version = CURL_SSLVERSION_SSLv2;
    }
#endif
#if SUPPORT_SSLv3
    void SetOption(const ssl::SSLv3& /*opt*/) {
        ssl_version = CURL_SSLVERSION_SSLv3;
    }
#endif
#if SUPPORT_TLSv1_0
    void SetOption(const ssl::TLSv1_0& /*opt*/) {
        ssl_version = CURL_SSLVERSION_TLSv1_0;
    }
#endif
#if SUPPORT_TLSv1_1
    void SetOption(const ssl::TLSv1_1& /*opt*/) {
        ssl_version = CURL_SSLVERSION_TLSv1_1;
    }
#endif
#if SUPPORT_TLSv1_2
    void SetOption(const ssl::TLSv1_2& /*opt*/) {
        ssl_version = CURL_SSLVERSION_TLSv1_2;
    }
#endif
#if SUPPORT_TLSv1_3
    void SetOption(const ssl::TLSv1_3& /*opt*/) {
        ssl_version = CURL_SSLVERSION_TLSv1_3;
    }
#endif
#if SUPPORT_MAX_TLS_VERSION
    void SetOption(const ssl::MaxTLSVersion& /*opt*/) {
        max_version = CURL_SSLVERSION_DEFAULT;
    }
#endif
#if SUPPORT_MAX_TLSv1_0
    void SetOption(const ssl::MaxTLSv1_0& opt) {
        max_version = CURL_SSLVERSION_MAX_TLSv1_0;
    }
#endif
#if SUPPORT_MAX_TLSv1_1
    void SetOption(const ssl::MaxTLSv1_1& /*opt*/) {
        max_version = CURL_SSLVERSION_MAX_TLSv1_1;
    }
#endif
#if SUPPORT_MAX_TLSv1_2
    void SetOption(const ssl::MaxTLSv1_2& /*opt*/) {
        max_version = CURL_SSLVERSION_MAX_TLSv1_2;
    }
#endif
#if SUPPORT_MAX_TLSv1_3
    void SetOption(const ssl::MaxTLSv1_3& /*opt*/) {
        max_version = CURL_SSLVERSION_MAX_TLSv1_3;
    }
#endif
    void SetOption(const ssl::CaInfo& opt) {
        ca_info = opt.filename.string();
    }
#if SUPPORT_CURLOPT_CAINFO_BLOB
    void SetOption(const ssl::CaInfoBlob& opt) {
        ca_info_blob = opt.blob;
    }
#endif
    void SetOption(const ssl::CaPath& opt) {
        ca_path = opt.filename.string();
    }
#if SUPPORT_CURLOPT_SSL_CTX_FUNCTION
    void SetOption(const ssl::CaBuffer& opt) {
        ca_buffer = opt.buffer;
    }

    /**
     * Sets the TLS context callback for this configuration.
     **/
    void SetOption(const ssl::SslCtxCallback& opt) {
        ssl_ctx_cb = opt;
    }
#endif
    void SetOption(const ssl::Crl& opt) {
        crl_file = opt.filename.string();
    }
    void SetOption(const ssl::Ciphers& opt) {
        ciphers = opt.ciphers;
    }
#if SUPPORT_TLSv13_CIPHERS
    void SetOption(const ssl::TLS13_Ciphers& opt) {
        tls13_ciphers = opt.ciphers;
    }
#endif
#if SUPPORT_SESSIONID_CACHE
    void SetOption(const ssl::SessionIdCache& opt) {
        session_id_cache = opt.enabled;
    }
#endif
};

namespace priv {

template <typename T>
void set_ssl_option(SslOptions& opts, T&& t) {
    opts.SetOption(std::forward<T>(t));
}

template <typename T, typename... Ts>
void set_ssl_option(SslOptions& opts, T&& t, Ts&&... ts) {
    set_ssl_option(opts, std::forward<T>(t));
    set_ssl_option(opts, std::forward<Ts>(ts)...);
}

} // namespace priv

EXPORT_CPR template <typename... Ts>
SslOptions Ssl(Ts&&... ts) {
    SslOptions opts;
    priv::set_ssl_option(opts, std::forward<Ts>(ts)...);
    return opts;
}

} // namespace cpr

#endif
