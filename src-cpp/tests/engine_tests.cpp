#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "bridge/extension_bridge.hpp"
#include "core/json.hpp"
#include "core/utf8.hpp"
#include "engine/download_engine.hpp"
#include "engine/download_types.hpp"
#include "engine/http_socket.hpp"
#include "engine/media_downloader.hpp"
#include "engine/sha256.hpp"
#include "engine/url_tools.hpp"
#include "win32/win32_clipboard.hpp"
#include "win32/win32_file.hpp"
#include "win32/win32_native_messaging.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace sdl;
using namespace sdl::engine;
using namespace sdl::win32;
using namespace sdl::bridge;

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::cerr << "FAIL at " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n"; \
        return 1; \
    } \
} while (0)

static std::wstring make_temp_test_dir(const std::wstring& suffix) {
    wchar_t tmp[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp);
    std::wstring dir = join_path(tmp, L"sdl_cpp_test_" + suffix + L"_" + std::to_wstring(GetCurrentProcessId()));
    create_directories(dir);
    return dir;
}

static void remove_dir_recursive(const std::wstring& dir) {
    std::vector<DirEntry> entries;
    if (list_directory(dir, entries)) {
        for (const auto& e : entries) {
            std::wstring p = join_path(dir, e.name);
            if (e.is_dir) remove_dir_recursive(p);
            else remove_file(p);
        }
    }
    RemoveDirectoryW(dir.c_str());
}

// Local Winsock2 HTTP server supporting Range requests and chunked responses for real socket tests.
class LocalHttpTestServer {
public:
    explicit LocalHttpTestServer(std::vector<uint8_t> payload, bool support_ranges = true,
                                  size_t send_chunk = 0, int send_delay_ms = 0)
        : payload_(std::move(payload)), support_ranges_(support_ranges),
          send_chunk_(send_chunk), send_delay_ms_(send_delay_ms) {}
    ~LocalHttpTestServer() { stop(); }

    uint16_t start() {
        ensure_winsock_initialized();
        listen_sock_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listen_sock_ == INVALID_SOCKET) return 0;

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = 0;
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        if (bind(listen_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) return 0;
        if (listen(listen_sock_, SOMAXCONN) != 0) return 0;

        sockaddr_in bound{};
        int blen = sizeof(bound);
        getsockname(listen_sock_, reinterpret_cast<sockaddr*>(&bound), &blen);
        port_ = ntohs(bound.sin_port);

        running_.store(true);
        thread_ = std::thread([this]() {
            while (running_.load()) {
                SOCKET c = accept(listen_sock_, nullptr, nullptr);
                if (c == INVALID_SOCKET) break;
                std::thread([this, c]() { serve(c); }).detach();
            }
        });
        return port_;
    }

    void stop() {
        if (!running_.exchange(false)) return;
        if (listen_sock_ != INVALID_SOCKET) {
            closesocket(listen_sock_);
            listen_sock_ = INVALID_SOCKET;
        }
        if (thread_.joinable()) thread_.join();
    }

    std::atomic<int> range_requests{0};
    std::atomic<uint64_t> last_range_start{0};

private:
    std::vector<uint8_t> payload_;
    bool support_ranges_ = true;
    size_t send_chunk_ = 0;
    int send_delay_ms_ = 0;
    SOCKET listen_sock_ = INVALID_SOCKET;
    uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread thread_;

    void serve(SOCKET c) {
        std::string req;
        char buf[2048];
        while (req.find("\r\n\r\n") == std::string::npos) {
            int n = recv(c, buf, sizeof(buf), 0);
            if (n <= 0) { closesocket(c); return; }
            req.append(buf, static_cast<size_t>(n));
        }
        // Check Range header
        std::string lower = to_lower_ascii(req);
        size_t rpos = lower.find("\r\nrange:");
        if (support_ranges_ && rpos != std::string::npos) {
            size_t eol = lower.find("\r\n", rpos + 2);
            std::string rline = trim_ascii(req.substr(rpos + 8, eol - (rpos + 8)));
            if (rline.rfind("bytes=", 0) == 0) {
                ++range_requests;
                std::string spec = rline.substr(6);
                size_t dash = spec.find('-');
                uint64_t start = std::strtoull(spec.substr(0, dash).c_str(), nullptr, 10);
                uint64_t end = spec.substr(dash + 1).empty()
                    ? (payload_.size() - 1)
                    : std::strtoull(spec.substr(dash + 1).c_str(), nullptr, 10);
                last_range_start.store(start);
                end = std::min<uint64_t>(end, payload_.size() - 1);
                uint64_t len = (end >= start) ? (end - start + 1) : 0;

                std::string hdr =
                    "HTTP/1.1 206 Partial Content\r\n"
                    "Content-Type: application/octet-stream\r\n"
                    "Content-Disposition: attachment; filename=\"test_archive.bin\"\r\n"
                    "ETag: \"etag-v1\"\r\n"
                    "Content-Range: bytes " + std::to_string(start) + "-" + std::to_string(end) + "/" + std::to_string(payload_.size()) + "\r\n"
                    "Content-Length: " + std::to_string(len) + "\r\n"
                    "Connection: close\r\n\r\n";
                send(c, hdr.data(), static_cast<int>(hdr.size()), 0);
                if (len > 0) {
                    if (send_chunk_ == 0) {
                        send(c, reinterpret_cast<const char*>(payload_.data() + start), static_cast<int>(len), 0);
                    } else {
                        uint64_t off = start;
                        while (off <= end && running_.load(std::memory_order_seq_cst)) {
                            size_t n = static_cast<size_t>(
                                std::min<uint64_t>(send_chunk_, end - off + 1));
                            if (send(c, reinterpret_cast<const char*>(payload_.data() + off),
                                     static_cast<int>(n), 0) <= 0) {
                                break;
                            }
                            off += n;
                            if (send_delay_ms_ > 0) {
                                std::this_thread::sleep_for(std::chrono::milliseconds(send_delay_ms_));
                            }
                        }
                    }
                }
                closesocket(c);
                return;
            }
        }

        std::string hdr =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: application/octet-stream\r\n"
            "Content-Length: " + std::to_string(payload_.size()) + "\r\n"
            "Connection: close\r\n\r\n";
        send(c, hdr.data(), static_cast<int>(hdr.size()), 0);
        if (!payload_.empty()) {
            send(c, reinterpret_cast<const char*>(payload_.data()), static_cast<int>(payload_.size()), 0);
        }
        closesocket(c);
    }
};

int main() {
    std::cout << "Test 1: JSON\n" << std::flush;
    // 1. JSON tests
    {
        std::string bom = "\xEF\xBB\xBF{\"hello\":\"world\\u0021\",\"n\":42,\"arr\":[true,null,1.5]}";
        auto v = JsonValue::parse(bom);
        CHECK(v.has_value());
        CHECK(v->get("hello").as_string() == "world!");
        CHECK(v->get("n").as_int() == 42);
        CHECK(v->get("arr").as_array().size() == 3);
        CHECK(v->get("arr").as_array()[0].as_bool() == true);
        CHECK(v->get("arr").as_array()[1].is_null());
        auto roundtrip = JsonValue::parse(v->dump(2));
        CHECK(roundtrip.has_value() && roundtrip->get("hello").as_string() == "world!");
    }

    // 2. SHA-256 tests (NIST vectors)
    std::cout << "Test 2: SHA-256\n" << std::flush;
    {
        CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        CHECK(sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        std::string err;
        auto norm = normalize_sha256("  BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD  ", &err);
        CHECK(norm.has_value() && *norm == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        CHECK(!normalize_sha256("short", &err).has_value());
    }

    // 3. Win32 File I/O concurrent overlapped writes
    std::cout << "Test 3: Win32File\n" << std::flush;
    {
        std::wstring dir = make_temp_test_dir(L"file");
        std::wstring path = join_path(dir, L"overlapped.bin");
        Win32File f;
        CHECK(f.open(path, Win32File::OpenMode::WriteCreateTruncate, true));
        CHECK(f.set_length(65536));

        std::atomic<bool> ok1{false};
        std::atomic<bool> ok2{false};
        std::thread t1([&]() {
            std::vector<uint8_t> a(32768, 0xAA);
            ok1.store(f.write_at(0, a.data(), a.size()));
        });
        std::thread t2([&]() {
            std::vector<uint8_t> b(32768, 0xBB);
            ok2.store(f.write_at(32768, b.data(), b.size()));
        });
        t1.join();
        t2.join();
        CHECK(ok1.load() && ok2.load());
        CHECK(f.flush());
        f.close();

        std::string read_back;
        CHECK(read_all_bytes(path, read_back));
        CHECK(read_back.size() == 65536);
        CHECK(static_cast<uint8_t>(read_back[0]) == 0xAA);
        CHECK(static_cast<uint8_t>(read_back[32767]) == 0xAA);
        CHECK(static_cast<uint8_t>(read_back[32768]) == 0xBB);
        CHECK(static_cast<uint8_t>(read_back[65535]) == 0xBB);
        remove_dir_recursive(dir);
    }

    // 4. Clipboard URL validation & filename sanitization
    std::cout << "Test 4: Clipboard\n" << std::flush;
    {
        CHECK(clipboard_download_url("  https://example.com/file.zip  ") == "https://example.com/file.zip");
        CHECK(!clipboard_download_url("not a url").has_value());
        CHECK(!clipboard_download_url("file:///C:/x.zip").has_value());
        CHECK(!clipboard_download_url("https://example.com/a b").has_value());
        CHECK(sanitize_filename("CON.txt") == "_CON.txt");
        CHECK(sanitize_filename("a/b:c?d.zip") == "a_b_c_d.zip");
    }

    // 5. Win32 Native Messaging framing over pipes
    std::cout << "Test 5: NativeMessaging\n" << std::flush;
    {
        HANDLE r_pipe = nullptr, w_pipe = nullptr;
        CHECK(CreatePipe(&r_pipe, &w_pipe, nullptr, 0));
        JsonValue msg = JsonValue::object();
        msg.set("command", "launch");
        CHECK(write_native_message_handle(w_pipe, msg));
        auto got = read_native_message_handle(r_pipe);
        CHECK(got.has_value() && got->get("command").as_string() == "launch");
        CloseHandle(r_pipe);
        CloseHandle(w_pipe);
    }

    // 6. Content-Range, Content-Disposition, Segments, Resume checks
    std::cout << "Test 6: Segments\n" << std::flush;
    {
        auto cr = parse_content_range("bytes 0-99/1000");
        CHECK(cr.has_value() && cr->start == 0 && cr->end == 99 && cr->total == 1000);
        auto fn = filename_from_content_disposition("attachment; filename=\"fallback.zip\"; filename*=UTF-8''real%20file.zip");
        CHECK(fn.has_value() && *fn == "real file.zip");

        auto segs = allocate_segments(4 * 1024 * 1024, 8);
        CHECK(segs.size() == 4);
        CHECK(segs[0].start == 0 && segs[3].end == 4 * 1024 * 1024 - 1);

        CHECK(is_version_newer("1.2.0", "1.0.0"));
        CHECK(!is_version_newer("1.0.0", "1.0.0"));
    }

    // 7. End-to-end Multi-Segment Download + SHA-256 verification via local Winsock2 server
    std::cout << "Test 7: Multi-Segment Download\n" << std::flush;
    {
        std::vector<uint8_t> payload(3 * 1024 * 1024 + 123);
        for (size_t i = 0; i < payload.size(); ++i) {
            payload[i] = static_cast<uint8_t>((i * 131 + 17) & 0xFF);
        }
        std::string expected_sha = sha256_hex(payload.data(), payload.size());

        LocalHttpTestServer server(payload, true);
        uint16_t port = server.start();

        std::wstring data_dir = make_temp_test_dir(L"engine_data");
        std::wstring save_dir = make_temp_test_dir(L"engine_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            JsonValue opts = JsonValue::object();
            opts.set("maxSegments", 4);
            opts.set("sha256", expected_sha);

            std::string err;
            auto dl = engine.add_download(
                "http://127.0.0.1:" + std::to_string(port) + "/payload.bin",
                std::nullopt, wide_to_utf8(save_dir), opts, err);
            CHECK(dl.has_value());

            bool completed = false;
            for (int i = 0; i < 100; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(dl->id);
                if (cur && cur->status == "complete") {
                    CHECK(cur->hash_verified == true);
                    CHECK(cur->total_size == payload.size());
                    CHECK(cur->segments.size() >= 3);
                    completed = true;
                    break;
                }
                if (cur && cur->status == "error") {
                    std::cerr << "Download error: " << cur->error.value_or("") << "\n";
                    return 1;
                }
            }
            CHECK(completed);
            CHECK(server.range_requests.load() >= 3);

            std::wstring out_file = join_path(save_dir, L"test_archive.bin");
            CHECK(file_exists(out_file));
            auto disk_sha = sha256_file(out_file);
            CHECK(disk_sha.has_value() && *disk_sha == expected_sha);
        }

        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 8. Pause/Resume + RateLimiter + Single-connection fallback test
    std::cout << "Test 8: Pause/Resume & RateLimiter\n" << std::flush;
    {
        RateLimiter rl;
        std::atomic<uint8_t> ctrl{kControlRunning};
        auto t0 = std::chrono::steady_clock::now();
        // 100 KB at 500 KB/s => ~200ms
        CHECK(rl.consume(100 * 1024, 500 * 1024, ctrl));
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        CHECK(ms >= 150);

        std::vector<uint8_t> payload(256 * 1024);
        for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<uint8_t>(i & 0xFF);
        std::string expected_sha = sha256_hex(payload.data(), payload.size());

        LocalHttpTestServer server(payload, false); // single-connection fallback
        uint16_t port = server.start();
        std::wstring data_dir = make_temp_test_dir(L"resume_data");
        std::wstring save_dir = make_temp_test_dir(L"resume_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", false);
            opts.set("sha256", expected_sha);
            std::string err;
            auto dl = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/single.bin",
                                          std::nullopt, wide_to_utf8(save_dir), opts, err);
            CHECK(dl.has_value() && dl->status == "paused");
            CHECK(engine.resume_download(dl->id));

            bool done = false;
            for (int i = 0; i < 80; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(dl->id);
                if (cur && cur->status == "complete") {
                    CHECK(cur->hash_verified == true);
                    done = true;
                    break;
                }
                if (cur && cur->status == "error") {
                    std::cerr << "Test 8 download error: " << cur->error.value_or("") << "\n";
                    break;
                }
            }
            if (!done) {
                auto cur = engine.get_download(dl->id);
                if (cur) std::cerr << "Test 8 final status=" << cur->status << " stage=" << cur->stage << " err=" << cur->error.value_or("") << "\n";
            }
            CHECK(done);
        }
        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 8b. Resume keeps partial bytes even when an earlier probe misreported
    // range support (the server is re-probed at the exact resume offset).
    std::cout << "Test 8b: Resume offset probe\n" << std::flush;
    {
        std::vector<uint8_t> payload(512 * 1024);
        for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<uint8_t>((i * 7) & 0xFF);
        std::string expected_sha = sha256_hex(payload.data(), payload.size());

        LocalHttpTestServer server(payload, true);
        uint16_t port = server.start();
        CHECK(port > 0);
        std::wstring data_dir = make_temp_test_dir(L"resume_offset_data");
        std::wstring save_dir = make_temp_test_dir(L"resume_offset_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", false);
            opts.set("sha256", expected_sha);
            std::string err;
            auto dl = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/resume-kept.bin",
                                          "resume-kept.bin", wide_to_utf8(save_dir), opts, err);
            CHECK(dl.has_value());

            const uint64_t partial = 64 * 1024;
            std::wstring tmp_path = join_path(save_dir, L"resume-kept.bin.syntax_tmp");
            std::ofstream out(wide_to_utf8(tmp_path), std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(partial));
            out.close();

            engine.mutate_download(dl->id, [&](Download& cur) {
                cur.total_size = payload.size();
                cur.downloaded_size = partial;
                cur.progress = 12.5;
                cur.resumable = false; // stale probe result
                cur.etag = "\"etag-v1\"";
                cur.segments = {Segment{0, 0, static_cast<uint64_t>(payload.size()) - 1, partial}};
            }, true);

            CHECK(engine.resume_download(dl->id));
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
            auto shortly = engine.get_download(dl->id);
            CHECK(shortly.has_value());
            CHECK(shortly->downloaded_size >= partial);

            bool done = false;
            for (int i = 0; i < 120; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(dl->id);
                if (cur && cur->status == "complete") {
                    CHECK(cur->hash_verified == true);
                    CHECK(cur->downloaded_size == payload.size());
                    CHECK(server.last_range_start.load() >= partial);
                    done = true;
                    break;
                }
                if (cur && cur->status == "error") {
                    std::cerr << "Test 8b error: " << cur->error.value_or("") << "\n";
                    break;
                }
            }
            CHECK(done);
        }
        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 8c. Re-adding the same URL must continue the existing partial instead of
    // truncating its temporary file and starting over.
    std::cout << "Test 8c: Duplicate add keeps partial\n" << std::flush;
    {
        std::vector<uint8_t> payload(256 * 1024);
        for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<uint8_t>((i * 13) & 0xFF);
        std::string expected_sha = sha256_hex(payload.data(), payload.size());

        LocalHttpTestServer server(payload, true);
        uint16_t port = server.start();
        CHECK(port > 0);
        std::wstring data_dir = make_temp_test_dir(L"dup_data");
        std::wstring save_dir = make_temp_test_dir(L"dup_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            std::string url = "http://127.0.0.1:" + std::to_string(port) + "/dup.bin";
            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", false);
            opts.set("sha256", expected_sha);
            std::string err;
            auto first = engine.add_download(url, std::string("dup.bin"), wide_to_utf8(save_dir), opts, err);
            CHECK(first.has_value());

            const uint64_t partial = 32 * 1024;
            std::wstring tmp_path = join_path(save_dir, L"dup.bin.syntax_tmp");
            std::ofstream out(wide_to_utf8(tmp_path), std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(partial));
            out.close();

            engine.mutate_download(first->id, [&](Download& cur) {
                cur.total_size = payload.size();
                cur.downloaded_size = partial;
                cur.progress = 12.5;
                cur.segments = {Segment{0, 0, static_cast<uint64_t>(payload.size()) - 1, partial}};
            }, true);

            JsonValue again = JsonValue::object();
            again.set("startImmediate", true);
            auto second = engine.add_download(url, std::string("dup.bin"), wide_to_utf8(save_dir), again, err);
            CHECK(second.has_value());
            CHECK(second->id == first->id);
            CHECK(second->downloaded_size >= partial);
            CHECK(engine.get_downloads().size() == 1);

            bool done = false;
            for (int i = 0; i < 120; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(first->id);
                if (cur && cur->status == "complete") {
                    CHECK(cur->downloaded_size == payload.size());
                    CHECK(server.last_range_start.load() >= partial);
                    done = true;
                    break;
                }
                if (cur && cur->status == "error") {
                    std::cerr << "Test 8c error: " << cur->error.value_or("") << "\n";
                    break;
                }
            }
            CHECK(done);
        }
        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 8d. Cancelling a download must keep its partial file so that Resume can
    // continue instead of silently restarting from zero.
    std::cout << "Test 8d: Cancel keeps partial\n" << std::flush;
    {
        std::vector<uint8_t> payload(8 * 1024 * 1024);
        for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<uint8_t>((i * 17) & 0xFF);
        std::string expected_sha = sha256_hex(payload.data(), payload.size());

        LocalHttpTestServer server(payload, true, 32 * 1024, 8);
        uint16_t port = server.start();
        CHECK(port > 0);
        std::wstring data_dir = make_temp_test_dir(L"cancel_data");
        std::wstring save_dir = make_temp_test_dir(L"cancel_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", true);
            opts.set("sha256", expected_sha);
            opts.set("maxSegments", static_cast<int64_t>(4));
            std::string err;
            auto dl = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/cancel.bin",
                                          std::string("cancel.bin"), wide_to_utf8(save_dir), opts, err);
            CHECK(dl.has_value());

            uint64_t seen = 0;
            for (int i = 0; i < 300; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                auto cur = engine.get_download(dl->id);
                if (!cur) break;
                if (cur->downloaded_size >= 512 * 1024) {
                    seen = cur->downloaded_size;
                    break;
                }
                if (cur->status == "complete" || cur->status == "error") break;
            }
            CHECK(seen >= 512 * 1024);

            CHECK(engine.cancel_download(dl->id));
            std::this_thread::sleep_for(std::chrono::milliseconds(150));

            std::wstring tmp_path = join_path(save_dir, L"cancel.bin.syntax_tmp");
            CHECK(file_exists(tmp_path));

            auto cancelled = engine.get_download(dl->id);
            CHECK(cancelled.has_value());
            CHECK(cancelled->status == "cancelled");
            CHECK(cancelled->downloaded_size >= 512 * 1024);
            const uint64_t cancelled_size = cancelled->downloaded_size;

            CHECK(engine.resume_download(dl->id));
            bool done = false;
            uint64_t min_after_resume = cancelled_size;
            for (int i = 0; i < 240; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(dl->id);
                if (cur) min_after_resume = std::min(min_after_resume, cur->downloaded_size);
                if (cur && cur->status == "complete") {
                    CHECK(cur->hash_verified == true);
                    CHECK(cur->downloaded_size == payload.size());
                    CHECK(min_after_resume >= cancelled_size);
                    done = true;
                    break;
                }
                if (cur && cur->status == "error") {
                    std::cerr << "Test 8d error: " << cur->error.value_or("") << "\n";
                    break;
                }
            }
            CHECK(done);
        }
        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 8e. A saved record whose partial file was deleted (for example by the old
    // cancel bug) must restart cleanly instead of hanging on missing bytes.
    std::cout << "Test 8e: Missing partial restarts\n" << std::flush;
    {
        std::vector<uint8_t> payload(4 * 1024 * 1024);
        for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<uint8_t>((i * 29) & 0xFF);
        std::string expected_sha = sha256_hex(payload.data(), payload.size());

        LocalHttpTestServer server(payload, true, 64 * 1024, 4);
        uint16_t port = server.start();
        CHECK(port > 0);
        std::wstring data_dir = make_temp_test_dir(L"missing_data");
        std::wstring save_dir = make_temp_test_dir(L"missing_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", false);
            opts.set("sha256", expected_sha);
            std::string err;
            auto dl = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/missing.bin",
                                          std::string("missing.bin"), wide_to_utf8(save_dir), opts, err);
            CHECK(dl.has_value());

            const uint64_t partial = 1024 * 1024;
            engine.mutate_download(dl->id, [&](Download& cur) {
                cur.total_size = payload.size();
                cur.downloaded_size = partial;
                cur.progress = 25.0;
                cur.segments = allocate_segments(payload.size(), 4);
                cur.segments[0].downloaded = partial / 2;
                cur.segments[1].downloaded = partial / 2;
            }, true);

            // No .syntax_tmp on disk: the recorded bytes cannot be reused.
            CHECK(!file_exists(join_path(save_dir, L"missing.bin.syntax_tmp")));
            CHECK(engine.resume_download(dl->id));

            bool done = false;
            for (int i = 0; i < 240; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(dl->id);
                if (cur && cur->status == "complete") {
                    CHECK(cur->hash_verified == true);
                    CHECK(cur->downloaded_size == payload.size());
                    done = true;
                    break;
                }
                if (cur && cur->status == "error") {
                    std::cerr << "Test 8e error: " << cur->error.value_or("") << "\n";
                    break;
                }
            }
            CHECK(done);
        }
        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 9. Extension Bridge server test (ephemeral port)
    std::cout << "Test 9: Extension Bridge\n" << std::flush;
    {
        std::wstring data_dir = make_temp_test_dir(L"bridge_data");
        DownloadEngine engine(data_dir);
        ExtensionBridgeServer bridge(engine);
        CHECK(bridge.start(0));
        uint16_t port = bridge.bound_port();
        CHECK(port > 0);

        HttpRequest req;
        req.method = "GET";
        req.url = "http://127.0.0.1:" + std::to_string(port) + "/api/status";
        req.headers.emplace_back("Origin", kExtensionOrigin);
        std::string body;
        HttpResult hr = http_execute(req, nullptr, nullptr, nullptr, &body);
        CHECK(hr.ok && hr.response.status_code == 200);
        auto json = JsonValue::parse(body);
        CHECK(json.has_value() && json->contains("activeDownloads") && json->contains("totalSpeed") && json->contains("version"));

        // Any valid 32-char Chromium unpacked extension ID origin is accepted
        HttpRequest dyn_req;
        dyn_req.method = "GET";
        dyn_req.url = "http://127.0.0.1:" + std::to_string(port) + "/api/status";
        dyn_req.headers.emplace_back("Origin", "chrome-extension://abcdefghijklmnopabcdefghijklmnop");
        std::string dyn_body;
        HttpResult dyn_hr = http_execute(dyn_req, nullptr, nullptr, nullptr, &dyn_body);
        CHECK(dyn_hr.ok && dyn_hr.response.status_code == 200);

        // Pause-all / Resume-all endpoints
        HttpRequest pause_all_req;
        pause_all_req.method = "POST";
        pause_all_req.url = "http://127.0.0.1:" + std::to_string(port) + "/api/pause-all";
        pause_all_req.headers.emplace_back("Origin", kExtensionOrigin);
        pause_all_req.headers.emplace_back("Content-Type", "application/json");
        pause_all_req.headers.emplace_back("Content-Length", "0");
        std::string pa_body;
        HttpResult pa_hr = http_execute(pause_all_req, nullptr, nullptr, nullptr, &pa_body);
        CHECK(pa_hr.ok && pa_hr.response.status_code == 200);

        // Untrusted origin should be rejected with 403
        HttpRequest bad_req;
        bad_req.method = "GET";
        bad_req.url = "http://127.0.0.1:" + std::to_string(port) + "/api/status";
        bad_req.headers.emplace_back("Origin", "https://evil.example");
        std::string bad_body;
        HttpResult bad_hr = http_execute(bad_req, nullptr, nullptr, nullptr, &bad_body);
        CHECK(bad_hr.ok && bad_hr.response.status_code == 403);

        bridge.stop();
        remove_dir_recursive(data_dir);
    }

    // 10. URL Tools (Batch wildcard expansion & Site Grabber HTML parser)
    std::cout << "Test 10: URL Tools\n" << std::flush;
    {
        auto exp = expand_batch_url_pattern("https://cdn.example.com/part_[08..11].zip", 50);
        CHECK(exp.size() == 4);
        CHECK(exp[0] == "https://cdn.example.com/part_08.zip");
        CHECK(exp[1] == "https://cdn.example.com/part_09.zip");
        CHECK(exp[3] == "https://cdn.example.com/part_11.zip");

        auto parsed = parse_batch_urls(
            "not-a-url\nhttps://cdn.example.com/a_[1..3].bin\r\nhttps://cdn.example.com/a_2.bin\n#comment",
            50);
        CHECK(parsed.size() == 3);
        CHECK(parsed[0] == "https://cdn.example.com/a_1.bin");
        CHECK(parsed[2] == "https://cdn.example.com/a_3.bin");

        std::string html =
            "<html><body>"
            "<a href=\"/releases/app-v2.zip\">Download</a>"
            "<a href=\"relative/readme.pdf\">Manual</a>"
            "<video><source src=\"https://media.example.com/stream.m3u8\"></video>"
            "<a href=\"javascript:void(0)\">Ignore</a>"
            "</body></html>";
        auto grabbed = extract_links_from_html(html, "https://example.com/downloads/index.html");
        CHECK(grabbed.size() == 3);
        CHECK(grabbed[0].url == "https://example.com/releases/app-v2.zip");
        CHECK(grabbed[0].category == "Compressed");
        CHECK(grabbed[1].url == "https://example.com/downloads/relative/readme.pdf");
        CHECK(grabbed[1].category == "Documents");
        CHECK(grabbed[2].is_stream && grabbed[2].category == "Videos");
    }

    // 11. Delete with disk removal & clear_completed
    std::cout << "Test 11: Delete With File & Clear Completed\n" << std::flush;
    {
        std::vector<uint8_t> payload(64 * 1024, 0x5A);
        LocalHttpTestServer server(payload, false);
        uint16_t port = server.start();
        std::wstring data_dir = make_temp_test_dir(L"del_data");
        std::wstring save_dir = make_temp_test_dir(L"del_save");
        {
            DownloadEngine engine(data_dir);
            JsonValue upd = JsonValue::object();
            upd.set("organizeByCategory", false);
            engine.update_settings(upd);

            std::string err;
            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", true);
            auto d1 = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/f1.bin",
                                          std::string("f1.bin"), wide_to_utf8(save_dir), opts, err);
            CHECK(d1.has_value());
            bool ok = false;
            for (int i = 0; i < 80; ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                auto cur = engine.get_download(d1->id);
                if (cur && cur->status == "complete") { ok = true; break; }
            }
            CHECK(ok);
            std::wstring p1 = join_path(save_dir, L"f1.bin");
            CHECK(file_exists(p1));
            CHECK(engine.delete_download(d1->id, true));
            CHECK(!file_exists(p1));
            CHECK(!engine.get_download(d1->id).has_value());

            JsonValue p_opts = JsonValue::object();
            p_opts.set("startImmediate", false);
            auto d2 = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/f2.bin",
                                          std::string("f2.bin"), wide_to_utf8(save_dir), p_opts, err);
            auto d3 = engine.add_download("http://127.0.0.1:" + std::to_string(port) + "/f3.bin",
                                          std::string("f3.bin"), wide_to_utf8(save_dir), p_opts, err);
            CHECK(d2.has_value() && d3.has_value());
            CHECK(engine.cancel_download(d2->id));
            CHECK(engine.clear_completed() == 1);
            CHECK(!engine.get_download(d2->id).has_value());
            CHECK(engine.get_download(d3->id).has_value());
        }
        server.stop();
        remove_dir_recursive(data_dir);
        remove_dir_recursive(save_dir);
    }

    // 12. Sliding-window SpeedMeter accuracy & bundled FFmpeg discovery
    std::cout << "Test 12: SpeedMeter & FFmpeg\n" << std::flush;
    {
        SpeedMeter meter(0);
        // 500 KB transferred instantly must stay bounded by >=0.5s denominator (no 1000x spike)
        uint64_t spd1 = meter.sample(500 * 1024);
        CHECK(spd1 > 0 && spd1 <= 1024 * 1024 + 4096);
        CHECK(meter.current() == spd1);
        // Stream switch where total drops must not produce spikes or underflow
        meter.sample(100 * 1024);
        meter.reset(0);
        CHECK(meter.current() == 0);

        CHECK(find_media_executable(L"yt-dlp").has_value());
        CHECK(find_media_executable(L"deno").has_value());
        CHECK(find_media_executable(L"ffmpeg").has_value());
        CHECK(find_media_executable(L"ffprobe").has_value());
    }

    // 13. v2.0.0 features: Queues, URL refresh, Duplicate detection, URL export/import, Base64/Proxy
    std::cout << "Test 13: Queues, Refresh, URL Lists & Proxy\n" << std::flush;
    {
        CHECK(base64_encode("user:pass") == "dXNlcjpwYXNz");
        ProxyConfig p;
        p.type = ProxyType::Socks5;
        p.host = "127.0.0.1";
        p.port = 1080;
        p.username = "u";
        p.password = "p";
        CHECK(p.enabled());
        CHECK(p.to_url_string() == "socks5://u:p@127.0.0.1:1080");
        CHECK(is_version_newer("2.0.0", "1.0.0"));

        std::wstring data_dir = make_temp_test_dir(L"q_data");
        std::wstring export_txt = join_path(data_dir, L"urls.txt");
        std::wstring export_ef2 = join_path(data_dir, L"urls.ef2");
        {
            DownloadEngine engine(data_dir);
            auto qs = engine.get_queues();
            CHECK(!qs.empty() && qs[0].name == "Main Queue");

            QueueConfig night;
            night.name = "Custom Night";
            night.max_concurrent = 2;
            night.post_action = "beep";
            qs.push_back(night);
            CHECK(engine.save_queues(qs));
            CHECK(engine.get_queues().size() >= 2);

            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", false);
            opts.set("queueName", "Custom Night");
            std::string err;
            auto dl = engine.add_download("https://example.com/old.zip", std::string("old.zip"), std::nullopt, opts, err);
            CHECK(dl.has_value() && dl->queue_name == "Custom Night");
            CHECK(engine.move_to_queue(dl->id, "Main Queue"));
            auto moved = engine.get_download(dl->id);
            CHECK(moved.has_value() && moved->queue_name == "Main Queue");

            CHECK(engine.find_duplicate_download("https://example.com/old.zip", "", "").has_value());
            CHECK(engine.refresh_download_url(dl->id, "https://example.com/fresh.zip", &err, false));
            auto ref = engine.get_download(dl->id);
            CHECK(ref.has_value() && ref->url == "https://example.com/fresh.zip");

            size_t cnt = 0;
            CHECK(engine.export_url_list(export_txt, cnt, err) && cnt == 1);
            CHECK(engine.export_url_list(export_ef2, cnt, err) && cnt == 1);
            size_t imp_cnt = 0;
            CHECK(engine.import_url_list(export_ef2, false, imp_cnt, err) && imp_cnt == 1);
        }
        remove_dir_recursive(data_dir);
    }

    // 14. In-app updater script generation & PE executable verification
    std::cout << "Test 14: In-App Updater & PE Verification\n" << std::flush;
    {
        std::string inst_script = build_in_app_update_script(
            "C:\\Temp\\setup.exe",
            "C:\\Users\\test\\AppData\\Local\\Programs\\Syntax Downloader",
            "C:\\Users\\test\\AppData\\Local\\Programs\\Syntax Downloader\\syntax-downloader.exe",
            true);
        CHECK(inst_script.find("\"C:\\Temp\\setup.exe\" /S /D=C:\\Users\\test\\AppData\\Local\\Programs\\Syntax Downloader") != std::string::npos);
        CHECK(inst_script.find("start \"\" \"C:\\Users\\test\\AppData\\Local\\Programs\\Syntax Downloader\\syntax-downloader.exe\"") != std::string::npos);

        std::string fresh_script = build_in_app_update_script(
            "C:\\Temp\\setup.exe",
            "C:\\Portable",
            "C:\\Users\\test\\AppData\\Local\\Programs\\Syntax Downloader\\syntax-downloader.exe",
            false);
        CHECK(fresh_script.find("\"C:\\Temp\\setup.exe\" /S\r\n") != std::string::npos);
        CHECK(fresh_script.find("/D=") == std::string::npos);

        std::wstring upd_dir = make_temp_test_dir(L"upd_pe");
        std::wstring html_file = join_path(upd_dir, L"bad.exe");
        std::wstring tiny_mz = join_path(upd_dir, L"tiny.exe");
        std::wstring valid_pe = join_path(upd_dir, L"good.exe");

        std::string html(70000, ' ');
        html[0] = '<'; html[1] = 'h';
        CHECK(write_bytes_atomic(html_file, html.data(), html.size()));
        std::string err;
        CHECK(!verify_pe_executable_file(html_file, err));

        std::string tiny(1024, '\0');
        tiny[0] = 'M'; tiny[1] = 'Z';
        CHECK(write_bytes_atomic(tiny_mz, tiny.data(), tiny.size()));
        CHECK(!verify_pe_executable_file(tiny_mz, err));

        std::string pe(70000, '\0');
        pe[0] = 'M'; pe[1] = 'Z';
        CHECK(write_bytes_atomic(valid_pe, pe.data(), pe.size()));
        CHECK(verify_pe_executable_file(valid_pe, err));

        remove_dir_recursive(upd_dir);
    }

    std::cout << "ALL C++ ENGINE & WIN32 TESTS PASSED\n";
    return 0;
}
