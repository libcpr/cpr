#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <curl/curl.h>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>

#if defined(__linux__) && INTPTR_MAX > INT32_MAX
#include <sys/mman.h>
#endif

#include "cpr/cprtypes.h"
#include "cpr/curlholder.h"
#include "cpr/util.h"

using namespace cpr;

TEST(UtilParseCookiesTests, BasicParseTest) {
    Cookies expectedCookies{{Cookie("status", "on", "127.0.0.1", false, "/", false, std::chrono::system_clock::from_time_t(1656908640)), Cookie("name", "debug", "127.0.0.1", false, "/", false, std::chrono::system_clock::from_time_t(0))}};
    curl_slist* raw_cookies = new curl_slist{
            (char*) "127.0.0.1\tFALSE\t/\tFALSE\t1656908640\tstatus\ton",
            new curl_slist{
                    (char*) "127.0.0.1\tFALSE\t/\tFALSE\t0\tname\tdebug",
                    nullptr,
            },
    };
    Cookies cookies = util::parseCookies(raw_cookies);
    for (auto cookie = cookies.begin(), expectedCookie = expectedCookies.begin(); cookie != cookies.end() && expectedCookie != expectedCookies.end(); cookie++, expectedCookie++) {
        EXPECT_EQ(expectedCookie->GetName(), cookie->GetName());
        EXPECT_EQ(expectedCookie->GetValue(), cookie->GetValue());
        EXPECT_EQ(expectedCookie->GetDomain(), cookie->GetDomain());
        EXPECT_EQ(expectedCookie->IsIncludingSubdomains(), cookie->IsIncludingSubdomains());
        EXPECT_EQ(expectedCookie->GetPath(), cookie->GetPath());
        EXPECT_EQ(expectedCookie->IsHttpsOnly(), cookie->IsHttpsOnly());
        EXPECT_FALSE(cookie->IsHttpOnly());
        EXPECT_EQ(expectedCookie->GetExpires(), cookie->GetExpires());
    }
    delete raw_cookies->next;
    delete raw_cookies;
}

TEST(UtilParseCookiesTests, ParsesCurlCookieList) {
    CurlHolder holder;
    const auto expires = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now() + std::chrono::hours{1});
    const std::string secure_cookie = ".example.com\tTRUE\t/account\tTRUE\t" + std::to_string(expires) + "\tsecure\t";
    ASSERT_EQ(CURLE_OK, curl_easy_setopt(holder.handle, CURLOPT_COOKIELIST, secure_cookie.c_str()));
    ASSERT_EQ(CURLE_OK, curl_easy_setopt(holder.handle, CURLOPT_COOKIELIST, "#HttpOnly_example.com\tFALSE\t/\tFALSE\t0\tsession\tabc%2Fdef"));

    curl_slist* raw_cookies = nullptr;
    ASSERT_EQ(CURLE_OK, curl_easy_getinfo(holder.handle, CURLINFO_COOKIELIST, &raw_cookies));
    Cookies cookies = util::parseCookies(raw_cookies);
    curl_slist_free_all(raw_cookies);
    ASSERT_EQ(2, std::distance(cookies.begin(), cookies.end()));

    const Cookie& secure = cookies["secure"];
    EXPECT_EQ(".example.com", secure.GetDomain());
    EXPECT_TRUE(secure.IsIncludingSubdomains());
    EXPECT_EQ("/account", secure.GetPath());
    EXPECT_TRUE(secure.IsHttpsOnly());
    EXPECT_FALSE(secure.IsHttpOnly());
    EXPECT_EQ(std::chrono::system_clock::from_time_t(expires), secure.GetExpires());
    EXPECT_TRUE(secure.GetValue().empty());

    const Cookie& session = cookies["session"];
    EXPECT_EQ("example.com", session.GetDomain());
    EXPECT_FALSE(session.IsIncludingSubdomains());
    EXPECT_EQ("/", session.GetPath());
    EXPECT_FALSE(session.IsHttpsOnly());
    EXPECT_TRUE(session.IsHttpOnly());
    EXPECT_EQ(std::chrono::system_clock::from_time_t(0), session.GetExpires());
    EXPECT_EQ("abc%2Fdef", session.GetValue());
}

TEST(UtilParseHeaderTests, BasicParseTest) {
    std::string header_string{
            "HTTP/1.1 200 OK\r\n"
            "Server: nginx\r\n"
            "Date: Sun, 05 Mar 2017 00:34:54 GMT\r\n"
            "Content-Type: application/json\r\n"
            "Content-Length: 351\r\n"
            "Connection: keep-alive\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Credentials: true\r\n"
            "\r\n"};
    Header header = util::parseHeader(header_string);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
    EXPECT_EQ(std::string{"Sun, 05 Mar 2017 00:34:54 GMT"}, header["Date"]);
    EXPECT_EQ(std::string{"application/json"}, header["Content-Type"]);
    EXPECT_EQ(std::string{"351"}, header["Content-Length"]);
    EXPECT_EQ(std::string{"keep-alive"}, header["Connection"]);
    EXPECT_EQ(std::string{"*"}, header["Access-Control-Allow-Origin"]);
    EXPECT_EQ(std::string{"true"}, header["Access-Control-Allow-Credentials"]);
}

TEST(UtilParseHeaderTests, NewlineTest) {
    std::string header_string{
            "HTTP/1.1 200 OK\r\n"
            "Auth:\n"
            "Access-Control-Allow-Credentials: true\r\n"
            "\r\n"};
    Header header = util::parseHeader(header_string);
    EXPECT_EQ(std::string{""}, header["Server"]);
    EXPECT_EQ(std::string{"true"}, header["Access-Control-Allow-Credentials"]);
}

TEST(UtilParseHeaderTests, SpaceNewlineTest) {
    std::string header_string{
            "HTTP/1.1 200 OK\r\n"
            "Auth: \n"
            "Access-Control-Allow-Credentials: true\r\n"
            "\r\n"};
    Header header = util::parseHeader(header_string);
    EXPECT_EQ(std::string{""}, header["Server"]);
    EXPECT_EQ(std::string{"true"}, header["Access-Control-Allow-Credentials"]);
}

TEST(UtilParseHeaderTests, CarriageReturnNewlineTest) {
    std::string header_string{
            "HTTP/1.1 200 OK\n"
            "Auth:\r\n"
            "Access-Control-Allow-Credentials: true\r\n"
            "\r\n"};
    Header header = util::parseHeader(header_string);
    EXPECT_EQ(std::string{""}, header["Server"]);
    EXPECT_EQ(std::string{"true"}, header["Access-Control-Allow-Credentials"]);
}

TEST(UtilParseHeaderTests, SpaceCarriageReturnNewlineTest) {
    std::string header_string{
            "HTTP/1.1 200 OK\n"
            "Auth: \r\n"
            "Access-Control-Allow-Credentials: true\r\n"
            "\r\n"};
    Header header = util::parseHeader(header_string);
    EXPECT_EQ(std::string{""}, header["Server"]);
    EXPECT_EQ(std::string{"true"}, header["Access-Control-Allow-Credentials"]);
}

TEST(UtilParseHeaderTests, BasicStatusLineTest) {
    std::string header_string{
            "HTTP/1.1 200 OK\r\n"
            "Server: nginx\r\n"
            "Content-Type: application/json\r\n"
            "\r\n"};
    std::string status_line;
    std::string reason;
    Header header = util::parseHeader(header_string, &status_line, &reason);
    EXPECT_EQ(std::string{"HTTP/1.1 200 OK"}, status_line);
    EXPECT_EQ(std::string{"OK"}, reason);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
    EXPECT_EQ(std::string{"application/json"}, header["Content-Type"]);
}

TEST(UtilParseHeaderTests, NewlineStatusLineTest) {
    std::string header_string{
            "HTTP/1.1 407 Proxy Authentication Required\n"
            "Server: nginx\r\n"
            "Content-Type: application/json\r\n"
            "\r\n"};
    std::string status_line;
    std::string reason;
    Header header = util::parseHeader(header_string, &status_line, &reason);
    EXPECT_EQ(std::string{"HTTP/1.1 407 Proxy Authentication Required"}, status_line);
    EXPECT_EQ(std::string{"Proxy Authentication Required"}, reason);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
    EXPECT_EQ(std::string{"application/json"}, header["Content-Type"]);
}

TEST(UtilParseHeaderTests, NoReasonSpaceTest) {
    std::string header_string{
            "HTTP/1.1 200 \n"
            "Server: nginx\r\n"
            "Content-Type: application/json\r\n"
            "\r\n"};
    std::string status_line;
    std::string reason;
    Header header = util::parseHeader(header_string, &status_line, &reason);
    EXPECT_EQ(std::string{"HTTP/1.1 200"}, status_line);
    EXPECT_EQ(std::string{""}, reason);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
    EXPECT_EQ(std::string{"application/json"}, header["Content-Type"]);
}

TEST(UtilParseHeaderTests, NoReasonTest) {
    std::string header_string{
            "HTTP/1.1 200\n"
            "Server: nginx\r\n"
            "Content-Type: application/json\r\n"
            "\r\n"};
    std::string status_line;
    std::string reason;
    Header header = util::parseHeader(header_string, &status_line, &reason);
    EXPECT_EQ(std::string{"HTTP/1.1 200"}, status_line);
    EXPECT_EQ(std::string{""}, reason);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
    EXPECT_EQ(std::string{"application/json"}, header["Content-Type"]);
}

TEST(UtilParseHeaderTests, NoReasonAfterRedirectTest) {
    std::string header_string{
            "HTTP/1.1 301 Moved Permanently\r\n"
            "Location: https://example.com/\r\n"
            "\r\n"
            "HTTP/2 200 \r\n"
            "Server: nginx\r\n"
            "\r\n"};
    std::string status_line;
    std::string reason;
    Header header = util::parseHeader(header_string, &status_line, &reason);
    EXPECT_EQ(std::string{"HTTP/2 200"}, status_line);
    EXPECT_EQ(std::string{""}, reason);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
}

/**
 * A colon in the reason phrase must not turn the status line into a header.
 **/
TEST(UtilParseHeaderTests, StatusLineReasonWithColonTest) {
    std::string header_string{
            "HTTP/1.1 599 Weird: Reason\r\n"
            "Server: nginx\r\n"
            "\r\n"};
    std::string status_line;
    std::string reason;
    Header header = util::parseHeader(header_string, &status_line, &reason);
    EXPECT_EQ(std::string{"HTTP/1.1 599 Weird: Reason"}, status_line);
    EXPECT_EQ(std::string{"Weird: Reason"}, reason);
    EXPECT_EQ(std::string{"nginx"}, header["Server"]);
    EXPECT_EQ(1, header.size());
}

TEST(UtilUrlEncodeTests, UnicodeEncoderTest) {
    std::string input = "一二三";
    std::string result{util::urlEncode(input)};
    std::string expected = "%E4%B8%80%E4%BA%8C%E4%B8%89";
    EXPECT_EQ(result, expected);
}

TEST(UtilUrlEncodeTests, AsciiEncoderTest) {
    std::string input = "Hello World!";
    std::string result{util::urlEncode(input)};
    std::string expected = "Hello%20World%21";
    EXPECT_EQ(result, expected);
}

TEST(UtilUrlDecodeTests, UnicodeDecoderTest) {
    std::string input = "%E4%B8%80%E4%BA%8C%E4%B8%89";
    std::string result{util::urlDecode(input)};
    std::string expected = "一二三";
    EXPECT_EQ(result, expected);
}

TEST(UtilUrlDecodeTests, AsciiDecoderTest) {
    std::string input = "Hello%20World%21";
    std::string result{util::urlDecode(input)};
    std::string expected = "Hello World!";
    EXPECT_EQ(result, expected);
}

TEST(UtilUrlEncodeTests, EmptyViewTest) {
    const std::string_view input{"Hello World!"};
    EXPECT_TRUE(util::urlEncode(input.substr(0, 0)).empty());
    EXPECT_TRUE(util::urlEncode(std::string_view{}).empty());
}

TEST(UtilUrlDecodeTests, EmptyViewTest) {
    const std::string_view input{"Hello%20World%21"};
    EXPECT_TRUE(util::urlDecode(input.substr(0, 0)).empty());
    EXPECT_TRUE(util::urlDecode(std::string_view{}).empty());
}

TEST(UtilUrlDecodeTests, NullByteTest) {
    const std::string result{util::urlDecode("a%00b")};
    const std::string expected{"a\0b", 3};
    EXPECT_EQ(result, expected);
}

#if defined(__linux__) && INTPTR_MAX > INT32_MAX
TEST(UtilUrlCodingTests, RejectInputLargerThanIntMax) {
    const size_t length = static_cast<size_t>(std::numeric_limits<int>::max()) + 1;
    void* memory = mmap(nullptr, length, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) {
        GTEST_SKIP() << "Unable to reserve virtual memory for the oversized view";
    }

    const std::string_view input{static_cast<const char*>(memory), length};
    EXPECT_TRUE(util::urlEncode(input).empty());
    EXPECT_TRUE(util::urlDecode(input).empty());
    EXPECT_EQ(0, munmap(memory, length));
}
#endif

TEST(UtilIsTrueTests, TrueTest) {
    {
        std::string input = "TRUE";
        bool output = util::isTrue(input);
        EXPECT_TRUE(output);
    }
    {
        std::string input = "True";
        bool output = util::isTrue(input);
        EXPECT_TRUE(output);
    }
    {
        std::string input = "true";
        bool output = util::isTrue(input);
        EXPECT_TRUE(output);
    }
}

TEST(UtilIsTrueTests, FalseTest) {
    {
        std::string input = "FALSE";
        bool output = util::isTrue(input);
        EXPECT_FALSE(output);
    }
    {
        std::string input = "False";
        bool output = util::isTrue(input);
        EXPECT_FALSE(output);
    }
    {
        std::string input = "false";
        bool output = util::isTrue(input);
        EXPECT_FALSE(output);
    }
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
