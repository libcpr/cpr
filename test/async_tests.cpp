#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <fstream>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cpr/cpr.h"
#include "cpr/filesystem.h"

#include "cpr/api.h"
#include "cpr/response.h"
#include "httpServer.hpp"

using namespace cpr;

static HttpServer* server = new HttpServer();

bool write_data(std::string_view /*data*/, intptr_t /*userdata*/) {
    return true;
}

TEST(AsyncTests, AsyncGetTest) {
    Url url{server->GetBaseUrl() + "/hello.html"};
    cpr::AsyncResponse future = cpr::GetAsync(url);
    std::string expected_text{"Hello world!"};
    cpr::Response response = future.get();
    EXPECT_EQ(expected_text, response.text);
    EXPECT_EQ(url, response.url);
    EXPECT_EQ(std::string{"text/html"}, response.header["content-type"]);
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ(response.primary_ip, "127.0.0.1");
    EXPECT_EQ(response.primary_port, server->GetPort());
}

TEST(AsyncTests, AsyncGetMultipleTest) {
    Url url{server->GetBaseUrl() + "/hello.html"};
    std::vector<AsyncResponse> responses;
    for (size_t i = 0; i < 10; ++i) {
        responses.emplace_back(cpr::GetAsync(url));
    }
    for (cpr::AsyncResponse& future : responses) {
        std::string expected_text{"Hello world!"};
        cpr::Response response = future.get();

// Sometimes on apple specific operating systems, this test fails with socket errors leading to could not connect.
// This is a known issue on macOS and not related to cpr.
#ifdef __APPLE__
        if (response.error.code == cpr::ErrorCode::OK) {
#endif
            EXPECT_EQ(expected_text, response.text);
            EXPECT_EQ(url, response.url);
            EXPECT_EQ(std::string{"text/html"}, response.header["content-type"]);
            EXPECT_EQ(200, response.status_code);
#ifdef __APPLE__
        } else {
            EXPECT_EQ(response.error.code, cpr::ErrorCode::COULDNT_CONNECT);
        }
#endif
    }
}

TEST(AsyncTests, AsyncGetMultipleReflectTest) {
    Url url{server->GetBaseUrl() + "/hello.html"};
    std::vector<AsyncResponse> responses;
    for (size_t i = 0; i < 100; ++i) {
        Parameters p{{"key", std::to_string(i)}};
        responses.emplace_back(cpr::GetAsync(url, p));
    }
    int i = 0;
    for (cpr::AsyncResponse& future : responses) {
        cpr::Response response = future.get();

// Sometimes on apple specific operating systems, this test fails with socket errors leading to could not connect.
// This is a known issue on macOS and not related to cpr.
#ifdef __APPLE__
        if (response.error.code == cpr::ErrorCode::OK) {
#endif
            std::string expected_text{"Hello world!"};
            EXPECT_EQ(expected_text, response.text);
            Url expected_url{url + "?key=" + std::to_string(i)};
            EXPECT_EQ(expected_url, response.url);
            EXPECT_EQ(std::string{"text/html"}, response.header["content-type"]);
            EXPECT_EQ(200, response.status_code);
#ifdef __APPLE__
        } else {
            EXPECT_EQ(response.error.code, cpr::ErrorCode::COULDNT_CONNECT);
        }
#endif
        ++i;
    }
}

TEST(AsyncTests, AsyncDownloadTest) {
    cpr::Url url{server->GetBaseUrl() + "/download_gzip.html"};
    cpr::AsyncResponse future = cpr::DownloadAsync(fs::path{"/tmp/aync_download"}, url, cpr::Header{{"Accept-Encoding", "gzip"}}, cpr::WriteCallback{write_data, 0});
    cpr::Response response = future.get();
    EXPECT_EQ(url, response.url);
    EXPECT_EQ(200, response.status_code);
    EXPECT_EQ(cpr::ErrorCode::OK, response.error.code);
}

/**
 * Takes two seconds to send slowUrlLength bytes, so requests to it are still running when the tests cancel them.
 **/
static Url slowUrl() {
    return Url{server->GetBaseUrl() + "/low_speed_timeout.html"};
}

static constexpr cpr_pf_arg_t slowUrlLength{240};

/**
 * Creates a progress callback that stores the number of bytes received so far.
 **/
static ProgressCallback trackProgress(std::atomic<cpr_pf_arg_t>& received) {
    return ProgressCallback{[&received](cpr_pf_arg_t, cpr_pf_arg_t downloadNow, cpr_pf_arg_t, cpr_pf_arg_t, intptr_t) {
        received = downloadNow;
        return true;
    }};
}

/**
 * Waits up to ten seconds for the first bytes of a response.
 **/
static bool waitForStart(const std::atomic<cpr_pf_arg_t>& received) {
    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (received == 0 && std::chrono::steady_clock::now() < end) {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    return received > 0;
}

/**
 * Wrappers without a cancellation state behave like the plain future.
 **/
TEST(AsyncCancelTests, WrapperWithoutCancellationState) {
    AsyncResponse empty;
    EXPECT_FALSE(empty.valid());
    EXPECT_FALSE(empty.IsCancelled());
    EXPECT_EQ(CancellationResult::invalid_operation, empty.Cancel());
    EXPECT_THROW(empty.wait(), std::logic_error);

    AsyncResponse converted = cpr::async([] { return Response{}; });
    EXPECT_EQ(CancellationResult::invalid_operation, converted.Cancel());
    EXPECT_FALSE(converted.IsCancelled());
    EXPECT_EQ(0, converted.get().status_code);

    AsyncResponse source = GetAsync(Url{server->GetBaseUrl() + "/hello.html"});
    empty = std::move(source);
    // NOLINTNEXTLINE(bugprone-use-after-move, hicpp-invalid-access-moved) A moved-from wrapper has to stay usable.
    EXPECT_FALSE(source.valid());
    EXPECT_EQ(CancellationResult::invalid_operation, source.Cancel());
    EXPECT_EQ(200, empty.get().status_code);
}

/**
 * The response is still usable where the wrapper without cancellation support is expected.
 **/
TEST(AsyncCancelTests, ConvertsToNonCancellableWrapper) {
    AsyncWrapper<Response> response = GetAsync(Url{server->GetBaseUrl() + "/hello.html"});
    EXPECT_EQ(200, response.get().status_code);
}

/**
 * Cancels a running request of the free functions.
 **/
TEST(AsyncCancelTests, GetAsyncInTransit) {
    std::atomic<cpr_pf_arg_t> received{0};
    AsyncResponse response = GetAsync(slowUrl(), trackProgress(received));
    ASSERT_TRUE(waitForStart(received));
    EXPECT_EQ(CancellationResult::success, response.Cancel());
    EXPECT_TRUE(response.IsCancelled());
    GlobalThreadPool::GetInstance()->Wait();
    EXPECT_LT(received, slowUrlLength);
    EXPECT_THROW(std::ignore = response.get(), std::logic_error);
}

/**
 * Cancels a running request whose method is selected at compile time.
 **/
TEST(AsyncCancelTests, RequestAsyncInTransit) {
    std::atomic<cpr_pf_arg_t> received{0};
    AsyncResponse response = RequestAsync<HTTPMethod::kGet>(slowUrl(), trackProgress(received));
    ASSERT_TRUE(waitForStart(received));
    EXPECT_EQ(CancellationResult::success, response.Cancel());
    GlobalThreadPool::GetInstance()->Wait();
    EXPECT_LT(received, slowUrlLength);
}

/**
 * Cancels a running download to a file. Its thread does not belong to the global thread pool, the wrapper joins it.
 **/
TEST(AsyncCancelTests, DownloadAsyncInTransit) {
    const fs::path path = fs::temp_directory_path() / "cpr_async_cancel_download";
    std::atomic<cpr_pf_arg_t> received{0};
    {
        AsyncResponse response = DownloadAsync(path, slowUrl(), trackProgress(received));
        ASSERT_TRUE(waitForStart(received));
        EXPECT_EQ(CancellationResult::success, response.Cancel());
    }
    EXPECT_LT(received, slowUrlLength);
    fs::remove(path);
}

/**
 * A cancelled response can be moved into a wrapper without cancellation support to wait until the request stopped using the file.
 **/
TEST(AsyncCancelTests, WaitForCancelledRequest) {
    const fs::path path = fs::temp_directory_path() / "cpr_async_cancel_session_download";
    std::atomic<cpr_pf_arg_t> received{0};
    const std::shared_ptr<Session> session = std::make_shared<Session>();
    session->SetUrl(slowUrl());
    session->SetProgressCallback(trackProgress(received));
    {
        std::ofstream file{path.string()};
        AsyncResponse response = session->DownloadAsync(file);
        ASSERT_TRUE(waitForStart(received));
        EXPECT_EQ(CancellationResult::success, response.Cancel());
        AsyncWrapper<Response> stopped = std::move(response);
        EXPECT_EQ(ErrorCode::ABORTED_BY_CALLBACK, stopped.get().error.code);
    }
    fs::remove(path);
}

/**
 * Cancelling a request must not affect later ones of the same session.
 **/
TEST(AsyncCancelTests, SessionIsReusableAfterCancel) {
    std::atomic<cpr_pf_arg_t> received{0};
    const std::shared_ptr<Session> session = std::make_shared<Session>();
    session->SetUrl(slowUrl());
    session->SetProgressCallback(trackProgress(received));
    AsyncResponse cancelled = session->GetAsync();
    ASSERT_TRUE(waitForStart(received));
    EXPECT_EQ(CancellationResult::success, cancelled.Cancel());
    GlobalThreadPool::GetInstance()->Wait();
    EXPECT_LT(received, slowUrlLength);

    session->SetUrl(Url{server->GetBaseUrl() + "/hello.html"});
    EXPECT_EQ("Hello world!", session->Get().text);
    EXPECT_EQ("Hello world!", session->GetAsync().get().text);
}

/**
 * The state passed to SetCancellationParam() keeps working for asynchronous requests.
 **/
TEST(AsyncCancelTests, SessionCancellationParam) {
    std::atomic<cpr_pf_arg_t> received{0};
    const std::shared_ptr<std::atomic_bool> state = std::make_shared<std::atomic_bool>(false);
    const std::shared_ptr<Session> session = std::make_shared<Session>();
    session->SetUrl(slowUrl());
    session->SetProgressCallback(trackProgress(received));
    session->SetCancellationParam(state);
    AsyncResponse response = session->GetAsync();
    ASSERT_TRUE(waitForStart(received));
    *state = true;
    EXPECT_EQ(ErrorCode::ABORTED_BY_CALLBACK, response.get().error.code);
}

/**
 * The callback receives the response of a request cancelled in transit.
 **/
TEST(AsyncCancelTests, CallbackInTransit) {
    std::atomic<cpr_pf_arg_t> received{0};
    std::promise<ErrorCode> error;
    auto response = GetCallback([&error](const Response& r) { error.set_value(r.error.code); }, slowUrl(), trackProgress(received));
    ASSERT_TRUE(waitForStart(received));
    EXPECT_EQ(CancellationResult::success, response.Cancel());
    EXPECT_EQ(ErrorCode::ABORTED_BY_CALLBACK, error.get_future().get());
}

/**
 * The callback of a session request receives the response as well and may use the session again.
 **/
TEST(AsyncCancelTests, SessionCallbackInTransit) {
    std::atomic<cpr_pf_arg_t> received{0};
    const std::shared_ptr<Session> session = std::make_shared<Session>();
    session->SetUrl(slowUrl());
    session->SetProgressCallback(trackProgress(received));
    std::promise<std::pair<ErrorCode, std::string>> result;
    auto response = session->GetCallback([&result, &session](const Response& r) {
        session->SetUrl(Url{server->GetBaseUrl() + "/hello.html"});
        result.set_value({r.error.code, session->Get().text});
    });
    ASSERT_TRUE(waitForStart(received));
    EXPECT_EQ(CancellationResult::success, response.Cancel());
    const std::pair<ErrorCode, std::string> expected{ErrorCode::ABORTED_BY_CALLBACK, "Hello world!"};
    EXPECT_EQ(expected, result.get_future().get());
}

/**
 * Requests cancelled while they are queued are never sent, but still call their callback.
 **/
TEST(AsyncCancelTests, CancelWhileQueued) {
    std::atomic_bool sent{false};
    std::atomic_size_t callbacks{0};
    const ProgressCallback progress{[&sent](cpr_pf_arg_t, cpr_pf_arg_t, cpr_pf_arg_t, cpr_pf_arg_t, intptr_t) {
        sent = true;
        return true;
    }};
    const auto then = [&callbacks](const Response& r) {
        EXPECT_EQ(ErrorCode::ABORTED_BY_CALLBACK, r.error.code);
        EXPECT_TRUE(r.GetCertInfos().empty());
        callbacks++;
    };
    const Url url{server->GetBaseUrl() + "/hello.html"};
    const std::shared_ptr<Session> session = std::make_shared<Session>();
    session->SetUrl(url);
    session->SetProgressCallback(progress);

    GlobalThreadPool::GetInstance()->Stop();
    AsyncResponse response = GetAsync(url, progress);
    AsyncResponse session_response = session->GetAsync();
    auto callback = GetCallback(then, url, progress);
    auto session_callback = session->GetCallback(then);
    EXPECT_EQ(CancellationResult::success, response.Cancel());
    EXPECT_EQ(CancellationResult::success, session_response.Cancel());
    EXPECT_EQ(CancellationResult::success, callback.Cancel());
    EXPECT_EQ(CancellationResult::success, session_callback.Cancel());
    GlobalThreadPool::GetInstance()->Start();
    GlobalThreadPool::GetInstance()->Wait();

    EXPECT_FALSE(sent);
    EXPECT_EQ(2, callbacks);
}

/**
 * Requests are completed even if nobody keeps their response.
 **/
TEST(AsyncCancelTests, DroppedResponsesAreNotCancelled) {
    std::atomic_size_t completed{0};
    const Url url{server->GetBaseUrl() + "/hello.html"};
    const WriteCallback write{[&completed](const std::string_view& data, intptr_t) {
        completed += data == "Hello world!" ? 1 : 0;
        return true;
    }};
    const auto then = [&completed](const Response& r) { completed += r.text == "Hello world!" ? 1 : 0; };
    const std::shared_ptr<Session> session = std::make_shared<Session>();
    session->SetUrl(url);
    const std::shared_ptr<Session> callback_session = std::make_shared<Session>();
    callback_session->SetUrl(url);

    // Queue all of them, so every response is dropped before its request starts
    GlobalThreadPool::GetInstance()->Stop();
    GetAsync(url, write);
    session->DownloadAsync(write);
    GetCallback(then, url);
    callback_session->GetCallback(then);
    GlobalThreadPool::GetInstance()->Start();
    GlobalThreadPool::GetInstance()->Wait();
    EXPECT_EQ(4, completed);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    ::testing::AddGlobalTestEnvironment(server);
    return RUN_ALL_TESTS();
}
