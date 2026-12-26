#include <cstddef>
#include <gtest/gtest.h>

#include <string>

#include "cpr/accept_encoding.h"
#include "cpr/cpr.h"

#include "cpr/api.h"
#include "cpr/callback.h"
#include "cpr/cprtypes.h"
#include "cpr/session.h"
#include "httpServer.hpp"


static cpr::HttpServer* server = new cpr::HttpServer();

bool write_data(std::string_view /*data*/, intptr_t /*userdata*/) {
    return true;
}

TEST(DownloadTests, DownloadHeaderGzip) {
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetUrl(url);
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(url, response.url);
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
}

TEST(DownloadTests, DownloadAcceptEncodingGzip) {
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetAcceptEncoding(cpr::AcceptEncoding{cpr::AcceptEncodingMethods::gzip});
    session.SetUrl(url);
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(url, response.url);
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
}

TEST(DownloadTests, RangeTestWholeFile) {
    const int64_t download_size = 9;
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetUrl(url);
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetRange(cpr::Range{std::nullopt, std::nullopt});
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(download_size, response.downloaded_bytes);
}

TEST(DownloadTests, RangeTestLowerLimit) {
    const int64_t download_size = 8;
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetUrl(url);
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetRange(cpr::Range{1, std::nullopt});
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(206, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(download_size, response.downloaded_bytes);
}

TEST(DownloadTests, RangeTestUpperLimit) {
    const int64_t download_size = 6;
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetUrl(url);
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetRange(cpr::Range{std::nullopt, download_size - 1});
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(206, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(download_size, response.downloaded_bytes);
}

TEST(DownloadTests, RangeTestLowerAndUpperLimit) {
    const int64_t download_size = 2;
    const int64_t start_from = 2;
    const int64_t finish_at = start_from + download_size - 1;
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetUrl(url);
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetRange(cpr::Range{start_from, finish_at});
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(206, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(download_size, response.downloaded_bytes);
}

TEST(DownloadTests, RangeTestMultipleRangesSet) {
    const int64_t num_parts = 2;
    const int64_t download_size = num_parts * (26 /*content range*/ + 4 /*\n*/) + ((num_parts + 1) * 15 /*boundary*/) + 2 /*--*/ + 6 /*data*/;
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetUrl(url);
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetMultiRange(cpr::MultiRange{cpr::Range{std::nullopt, 3}, cpr::Range{5, 6}});
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(206, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(download_size, response.downloaded_bytes);
}

TEST(DownloadTests, RangeTestMultipleRangesOption) {
    const int64_t num_parts = 3;
    const int64_t download_size = num_parts * (26 /*content range*/ + 4 /*\n*/) + ((num_parts + 1) * 15 /*boundary*/) + 2 /*--*/ + 7 /*data*/;
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::Session session;
    session.SetUrl(url);
    session.SetHeader(cpr::Header{{"Accept-Encoding", "gzip"}});
    session.SetOption(cpr::MultiRange{cpr::Range{std::nullopt, 2}, cpr::Range{4, 5}, cpr::Range{7, 8}});
    cpr::Response response = session.Download(cpr::WriteCallback{write_data, 0});
    EXPECT_EQ(206, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(download_size, response.downloaded_bytes);
}

bool real_write_data(std::string_view data, intptr_t userdata) {
    // NOLINTNEXTLINE (cppcoreguidelines-pro-type-reinterpret-cast)
    std::string* dst = reinterpret_cast<std::string*>(userdata);
    *dst += data;
    return true;
}

TEST(DownloadTests, GetDownloadFileLengthUsesParametersHeaderAndHead) {
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    // Leaves a custom request method behind
    session.Post();

    std::string request;
    session.SetParameters(cpr::Parameters{{"token", "a b"}});
    session.SetHeader(cpr::Header{{"X-Token", "secret"}});
    session.SetDebugCallback(cpr::DebugCallback{[&request](cpr::DebugCallback::InfoType type, std::string_view data, intptr_t /*userdata*/) {
        if (type == cpr::DebugCallback::InfoType::HEADER_OUT) {
            request += data;
        }
    }});
    session.GetDownloadFileLength();
    EXPECT_EQ(0, request.find("HEAD /get_download_file_length.html?token=a%20b HTTP/1.1\r\n")) << request;
    EXPECT_NE(std::string::npos, request.find("\r\nX-Token: secret\r\n")) << request;
}

TEST(DownloadTests, GetDownloadFileLength) {
    cpr::Url url{server->GetBaseUrl() + "/get_download_file_length.html"};
    cpr::Session session;
    session.SetUrl(url);
    auto len = session.GetDownloadFileLength();
    EXPECT_EQ(len, -1);

    std::string strFileData;
    cpr::Response response = session.Download(cpr::WriteCallback{real_write_data, (intptr_t) &strFileData});
    EXPECT_EQ(url, response.url);
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
    EXPECT_EQ(strFileData, "this is a file content.");
}

class ProceedInterceptor : public cpr::Interceptor {
  public:
    cpr::Response intercept(cpr::Session& session) override {
        return proceed(session);
    }
};

class SetWriteCallbackInterceptor : public cpr::Interceptor {
  public:
    std::string received;

    cpr::Response intercept(cpr::Session& session) override {
        session.SetWriteCallback(cpr::WriteCallback{real_write_data, reinterpret_cast<intptr_t>(&received)});
        return proceed(session);
    }
};

std::string read_and_remove_file(const std::string& path) {
    std::ifstream file{path, std::ios::binary};
    std::string content{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    file.close();
    std::remove(path.c_str());
    return content;
}

TEST(DownloadTests, GetAfterCallbackDownload) {
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    std::string downloaded;
    session.Download(cpr::WriteCallback{real_write_data, (intptr_t) &downloaded});
    EXPECT_EQ("this is a file content.", downloaded);

    // The callback is only meant for the download
    const cpr::Response response = session.Get();
    EXPECT_EQ("this is a file content.", response.text);
    EXPECT_EQ("this is a file content.", downloaded);
}

TEST(DownloadTests, SessionWriteCallbackAfterFileDownload) {
    const std::string path{"cpr_session_write_callback_after_file_download.txt"};
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    std::string received;
    session.SetWriteCallback(cpr::WriteCallback{real_write_data, (intptr_t) &received});
    {
        std::ofstream file{path, std::ios::binary};
        session.Download(file);
    }
    EXPECT_EQ("", received);

    // The stream does not exist any more, so this has to go to the callback of the session
    session.Get();
    EXPECT_EQ("this is a file content.", received);
    EXPECT_EQ("this is a file content.", read_and_remove_file(path));
}

TEST(DownloadTests, LastResponseCallbackIsUsed) {
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    std::string received;
    const cpr::WriteCallback write_callback{real_write_data, (intptr_t) &received};
    const cpr::ServerSentEventCallback sse_callback{[](cpr::ServerSentEvent&& /*event*/, intptr_t /*userdata*/) { return true; }};

    session.SetWriteCallback(write_callback);
    session.SetServerSentEventCallback(sse_callback);
    session.Get();
    EXPECT_EQ("", received);

    session.SetWriteCallback(write_callback);
    session.Get();
    EXPECT_EQ("this is a file content.", received);
}

TEST(DownloadTests, FileDownloadWithInterceptor) {
    const std::string path{"cpr_file_download_with_interceptor.txt"};
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    session.AddInterceptor(std::make_shared<ProceedInterceptor>());
    cpr::Response response;
    {
        std::ofstream file{path, std::ios::binary};
        response = session.Download(file);
    }
    EXPECT_EQ("", response.text);
    EXPECT_EQ("this is a file content.", read_and_remove_file(path));
}

TEST(DownloadTests, CallbackDownloadWithInterceptor) {
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    session.AddInterceptor(std::make_shared<ProceedInterceptor>());
    std::string downloaded;
    session.Download(cpr::WriteCallback{real_write_data, (intptr_t) &downloaded});
    EXPECT_EQ("this is a file content.", downloaded);
}

TEST(DownloadTests, FileDownloadPreservesTargetWhenInterceptorSetsCallback) {
    const std::string path{"cpr_interceptor_write_callback_download.txt"};
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    auto interceptor = std::make_shared<SetWriteCallbackInterceptor>();
    session.AddInterceptor(interceptor);
    {
        std::ofstream file{path, std::ios::binary};
        ASSERT_TRUE(file);
        EXPECT_EQ(200, session.Download(file).status_code);
    }
    EXPECT_TRUE(interceptor->received.empty());
    EXPECT_EQ("this is a file content.", read_and_remove_file(path));
}

TEST(DownloadTests, DownloadCallbackReleasesCapturedResources) {
    cpr::Session session;
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    auto data = std::make_shared<std::string>();
    std::weak_ptr<std::string> lifetime = data;
    const cpr::Response response = session.Download(cpr::WriteCallback{[data](std::string_view chunk, intptr_t) {
        data->append(chunk);
        return true;
    }});
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ("this is a file content.", *data);
    data.reset();
    EXPECT_TRUE(lifetime.expired());
}

TEST(DownloadTests, GetDownloadFileLengthAfterMultipartGet) {
    cpr::Session session;
    session.SetMultipart(cpr::Multipart{{"x", "5"}});
    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/body_get.html"});
    ASSERT_EQ(200, session.Get().status_code);

    session.SetUrl(cpr::Url{server->GetBaseUrl() + "/get_download_file_length.html"});
    EXPECT_EQ(-1, session.GetDownloadFileLength());
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    ::testing::AddGlobalTestEnvironment(server);
    return RUN_ALL_TESTS();
}
