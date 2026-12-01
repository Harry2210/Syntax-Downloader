#define NOMINMAX
#include "bridge/extension_bridge.hpp"
#include "core/json.hpp"
#include "core/utf8.hpp"
#include "engine/http_socket.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace sdl::bridge {

namespace {

bool send_all_sock(SOCKET s, const char* data, size_t len) {
    size_t sent_total = 0;
    while (sent_total < len) {
        int n = ::send(s, data + sent_total, static_cast<int>(len - sent_total), 0);
        if (n <= 0) return false;
        sent_total += static_cast<size_t>(n);
    }
    return true;
}

bool write_http_response(SOCKET s, int status, const JsonValue& payload, const std::string& cors_origin) {
    std::string body = payload.dump();
    const char* reason = "Internal Server Error";
    switch (status) {
        case 200: reason = "OK"; break;
        case 400: reason = "Bad Request"; break;
        case 403: reason = "Forbidden"; break;
        case 404: reason = "Not Found"; break;
        default: break;
    }
    std::string resp = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n"
                       "Content-Type: application/json; charset=utf-8\r\n"
                       "Content-Length: " + std::to_string(body.size()) + "\r\n"
                       "Connection: close\r\n";
    if (!cors_origin.empty()) {
        resp += "Access-Control-Allow-Origin: " + cors_origin + "\r\n"
                "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                "Access-Control-Allow-Headers: Content-Type\r\n"
                "Access-Control-Allow-Private-Network: true\r\n";
    }
    resp += "\r\n";
    resp += body;
    return send_all_sock(s, resp.data(), resp.size());
}

bool read_extension_request(SOCKET s, ExtensionRequest& req, std::string& err) {
    std::string raw;
    raw.reserve(4096);
    char chunk[4096];
    size_t header_end = std::string::npos;

    while (true) {
        header_end = raw.find("\r\n\r\n");
        if (header_end != std::string::npos) break;
        if (raw.size() >= 16 * 1024) {
            err = "Request headers exceed the 16 KiB limit";
            return false;
        }
        int got = ::recv(s, chunk, sizeof(chunk), 0);
        if (got <= 0) {
            err = "Extension closed connection before sending headers";
            return false;
        }
        raw.append(chunk, static_cast<size_t>(got));
    }

    std::string header_text = raw.substr(0, header_end);
    size_t line_end = header_text.find("\r\n");
    std::string req_line = (line_end == std::string::npos) ? header_text : header_text.substr(0, line_end);

    size_t sp1 = req_line.find(' ');
    size_t sp2 = (sp1 == std::string::npos) ? std::string::npos : req_line.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) {
        err = "Malformed HTTP request line";
        return false;
    }
    req.method = req_line.substr(0, sp1);
    std::string full_target = req_line.substr(sp1 + 1, sp2 - sp1 - 1);
    size_t q = full_target.find('?');
    req.path = (q == std::string::npos) ? full_target : full_target.substr(0, q);
    std::string proto = trim_ascii(req_line.substr(sp2 + 1));
    if (proto != "HTTP/1.1") {
        err = "Only HTTP/1.1 requests are supported";
        return false;
    }

    std::map<std::string, std::string> headers;
    if (line_end != std::string::npos) {
        size_t pos = line_end + 2;
        while (pos < header_text.size()) {
            size_t next = header_text.find("\r\n", pos);
            std::string line = (next == std::string::npos) ? header_text.substr(pos) : header_text.substr(pos, next - pos);
            size_t colon = line.find(':');
            if (colon == std::string::npos) {
                err = "Malformed HTTP header";
                return false;
            }
            std::string name = to_lower_ascii(trim_ascii(line.substr(0, colon)));
            std::string val = trim_ascii(line.substr(colon + 1));
            if (headers.count(name)) {
                err = "Duplicate HTTP header: " + name;
                return false;
            }
            headers[name] = val;
            if (next == std::string::npos) break;
            pos = next + 2;
        }
    }

    if (headers.count("transfer-encoding")) {
        err = "Transfer-encoded request bodies are not supported";
        return false;
    }

    size_t content_length = 0;
    if (headers.count("content-length")) {
        const std::string& cl = headers["content-length"];
        if (cl.empty() || !std::all_of(cl.begin(), cl.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
            err = "Invalid Content-Length";
            return false;
        }
        content_length = static_cast<size_t>(std::strtoull(cl.c_str(), nullptr, 10));
    }
    if (content_length > kMaxExtensionRequestBytes) {
        err = "Request body exceeds the 1 MiB limit";
        return false;
    }

    req.host = headers["host"];
    req.origin = headers["origin"];
    req.content_type = headers["content-type"];
    req.body = raw.substr(header_end + 4);
    if (req.body.size() > content_length) {
        err = "Unexpected bytes after request body";
        return false;
    }
    while (req.body.size() < content_length) {
        int got = ::recv(s, chunk, sizeof(chunk), 0);
        if (got <= 0) {
            err = "Extension closed connection before sending body";
            return false;
        }
        req.body.append(chunk, static_cast<size_t>(got));
        if (req.body.size() > content_length) {
            err = "Unexpected bytes after request body";
            return false;
        }
    }
    return true;
}

JsonValue bridge_download_options(const JsonValue& payload, std::optional<uint64_t> max_segments_override) {
    JsonValue opts = JsonValue::object();
    opts.set("isStream", payload.get("isStream").as_bool(false));
    uint64_t segs = max_segments_override.value_or(
        payload.contains("maxSegments") && payload.get("maxSegments").is_number()
            ? payload.get("maxSegments").as_uint64(16)
            : 16);
    segs = std::clamp<uint64_t>(segs, 1, 32);
    opts.set("maxSegments", segs);
    opts.set("referrer", payload.get("referrer").as_string());
    opts.set("cookies", payload.get("cookies").as_string());
    opts.set("userAgent", payload.get("userAgent").as_string());
    return opts;
}

} // namespace

namespace {
bool is_chromium_extension_origin(const std::string& origin) {
    auto check_prefix = [&](const char* prefix) -> bool {
        size_t plen = std::strlen(prefix);
        if (origin.rfind(prefix, 0) != 0) return false;
        std::string id = origin.substr(plen);
        if (id.size() != 32) return false;
        return std::all_of(id.begin(), id.end(), [](unsigned char c) {
            return c >= 'a' && c <= 'p';
        });
    };
    return check_prefix("chrome-extension://") || check_prefix("extension://");
}
} // namespace

bool valid_extension_request(const std::string& host, const std::string& origin,
                             const std::string& method, const std::string& content_type) {
    if (host != kExtensionBridgeAddr && host.rfind("127.0.0.1:", 0) != 0) {
        return false;
    }
    if (origin == kExtensionOrigin || is_chromium_extension_origin(origin)) return true;
    if (!origin.empty()) return false;
    if (method == "GET") return true;
    if (method == "POST") {
        size_t semi = content_type.find(';');
        std::string ct = trim_ascii(semi == std::string::npos ? content_type : content_type.substr(0, semi));
        return iequals_ascii(ct, "application/json");
    }
    return false;
}

bool focus_existing_instance() {
    engine::ensure_winsock_initialized();
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;

    u_long nb = 1;
    ioctlsocket(s, FIONBIO, &nb);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(36855);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    int rc = connect(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if (rc == SOCKET_ERROR) {
        int wsa = WSAGetLastError();
        if (wsa != WSAEWOULDBLOCK && wsa != WSAEINPROGRESS) {
            closesocket(s);
            return false;
        }
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(s, &wfds);
        timeval tv{0, 200000}; // 200ms
        if (select(0, nullptr, &wfds, nullptr, &tv) <= 0) {
            closesocket(s);
            return false;
        }
        int so_err = 0;
        int so_len = sizeof(so_err);
        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &so_len);
        if (so_err != 0) {
            closesocket(s);
            return false;
        }
    }

    nb = 0;
    ioctlsocket(s, FIONBIO, &nb);
    DWORD timeout_ms = 1200;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    bool ok = false;
    const char req[] =
        "POST /api/focus HTTP/1.1\r\n"
        "Host: 127.0.0.1:36855\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: 2\r\n"
        "Connection: close\r\n\r\n{}";
    if (send_all_sock(s, req, sizeof(req) - 1)) {
        char buf[512];
        int n = ::recv(s, buf, sizeof(buf) - 1, 0);
        if (n > 0) {
            buf[n] = '\0';
            if (std::string(buf).rfind("HTTP/1.1 200", 0) == 0) ok = true;
        }
    }
    closesocket(s);
    return ok;
}

ExtensionBridgeServer::ExtensionBridgeServer(engine::DownloadEngine& engine) : engine_(engine) {}

ExtensionBridgeServer::~ExtensionBridgeServer() {
    stop();
}

bool ExtensionBridgeServer::start(uint16_t port, std::string* err) {
    engine::ensure_winsock_initialized();
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        if (err) *err = "Could not create extension bridge socket";
        return false;
    }

    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (bind(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        int code = WSAGetLastError();
        closesocket(s);
        if (err) *err = "Could not bind 127.0.0.1:" + std::to_string(port) + " (WSA " + std::to_string(code) + ")";
        return false;
    }
    if (listen(s, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(s);
        if (err) *err = "listen() failed on extension bridge socket";
        return false;
    }

    sockaddr_in actual{};
    int alen = sizeof(actual);
    if (getsockname(s, reinterpret_cast<sockaddr*>(&actual), &alen) == 0) {
        port_ = ntohs(actual.sin_port);
    } else {
        port_ = port;
    }

    listen_sock_ = static_cast<uintptr_t>(s);
    running_.store(true, std::memory_order_seq_cst);
    accept_thread_ = std::thread(&ExtensionBridgeServer::accept_loop, this);
    return true;
}

void ExtensionBridgeServer::stop() {
    if (!running_.exchange(false, std::memory_order_seq_cst)) return;
    SOCKET s = static_cast<SOCKET>(listen_sock_);
    if (s != INVALID_SOCKET) {
        closesocket(s);
        listen_sock_ = static_cast<uintptr_t>(INVALID_SOCKET);
    }
    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }
}

void ExtensionBridgeServer::accept_loop() {
    while (running_.load(std::memory_order_seq_cst)) {
        SOCKET ls = static_cast<SOCKET>(listen_sock_);
        if (ls == INVALID_SOCKET) break;
        SOCKET client = accept(ls, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (!running_.load(std::memory_order_seq_cst)) break;
            continue;
        }
        std::thread([this, client]() {
            handle_client(static_cast<uintptr_t>(client));
        }).detach();
    }
}

void ExtensionBridgeServer::handle_client(uintptr_t client_sock_val) {
    SOCKET s = static_cast<SOCKET>(client_sock_val);
    DWORD timeout_ms = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    ExtensionRequest req;
    std::string err;
    if (!read_extension_request(s, req, err)) {
        closesocket(s);
        return;
    }

    if (!valid_extension_request(req.host, req.origin, req.method, req.content_type)) {
        JsonValue body = JsonValue::object();
        body.set("error", "Only the Syntax Downloader browser extension can access this service");
        write_http_response(s, 403, body, "");
        closesocket(s);
        return;
    }

    if (req.method == "OPTIONS") {
        if (req.origin != kExtensionOrigin && !is_chromium_extension_origin(req.origin)) {
            JsonValue body = JsonValue::object();
            body.set("error", "Only the Syntax Downloader browser extension can access this service");
            write_http_response(s, 403, body, "");
        } else {
            write_http_response(s, 200, JsonValue::object(), req.origin);
        }
        closesocket(s);
        return;
    }

    std::string cors = req.origin.empty() ? "*" : req.origin;
    int status = 200;
    JsonValue out = JsonValue::object();

    if (req.method == "GET" && req.path == "/api/status") {
        out.set("activeDownloads", static_cast<int64_t>(engine_.active_download_count()));
        out.set("totalSpeed", engine_.active_download_speed());
        out.set("speedLimit", engine_.current_speed_limit());
        out.set("version", engine::kAppVersion);
    } else if (req.method == "GET" && req.path == "/api/downloads") {
        auto list = engine_.get_downloads();
        JsonValue arr = JsonValue::array();
        for (const auto& d : list) arr.push_back(d.to_json());
        out.set("downloads", std::move(arr));
    } else if (req.method == "POST" && req.path == "/api/focus") {
        engine_.request_focus();
        out.set("success", true);
    } else if (req.method == "POST" && req.path == "/api/pause-all") {
        engine_.pause_all();
        out.set("success", true);
    } else if (req.method == "POST" && req.path == "/api/resume-all") {
        engine_.resume_all();
        out.set("success", true);
    } else if (req.method == "POST" && req.path == "/api/download") {
        std::string jerr;
        auto payload = JsonValue::parse(req.body, &jerr);
        if (!payload || !payload->is_object()) {
            status = 400;
            out.set("error", "Invalid JSON request: " + jerr);
        } else {
            std::string url = payload->get("url").as_string();
            if (url.empty()) {
                status = 400;
                out.set("error", "Download URL is required");
            } else {
                std::optional<std::string> fn;
                if (payload->get("filename").is_string()) fn = payload->get("filename").as_string();
                std::string add_err;
                auto dl = engine_.add_download(url, fn, std::nullopt, bridge_download_options(*payload, std::nullopt), add_err);
                if (!dl) {
                    status = 400;
                    out.set("error", add_err);
                } else {
                    out.set("success", true);
                    out.set("download", dl->to_json());
                }
            }
        }
    } else if (req.method == "POST" && req.path == "/api/batch-download") {
        std::string jerr;
        auto payload = JsonValue::parse(req.body, &jerr);
        if (!payload || !payload->is_object() || !payload->get("items").is_array()) {
            status = 400;
            out.set("error", "A list of download items is required");
        } else {
            const auto& items = payload->get("items").as_array();
            if (items.empty() || items.size() > 100) {
                status = 400;
                out.set("error", "Batch must contain between 1 and 100 downloads");
            } else {
                std::optional<uint64_t> max_segs;
                if (payload->get("maxSegments").is_number()) max_segs = payload->get("maxSegments").as_uint64(16);
                JsonValue downloads_arr = JsonValue::array();
                JsonValue failures_arr = JsonValue::array();
                for (const auto& item : items) {
                    std::string url = item.get("url").as_string();
                    std::optional<std::string> fn;
                    if (item.get("filename").is_string()) fn = item.get("filename").as_string();
                    std::string add_err;
                    auto dl = engine_.add_download(url, fn, std::nullopt, bridge_download_options(item, max_segs), add_err);
                    if (dl) {
                        downloads_arr.push_back(dl->to_json());
                    } else {
                        JsonValue f = JsonValue::object();
                        f.set("url", url);
                        f.set("error", add_err);
                        failures_arr.push_back(std::move(f));
                    }
                }
                if (downloads_arr.as_array().empty()) {
                    status = 400;
                    out.set("error", "No downloads could be queued");
                } else {
                    out.set("queued", static_cast<int64_t>(downloads_arr.as_array().size()));
                    out.set("failed", std::move(failures_arr));
                    out.set("downloads", std::move(downloads_arr));
                }
            }
        }
    } else if (req.method == "POST" &&
               (req.path.rfind("/api/pause/", 0) == 0 ||
                req.path.rfind("/api/resume/", 0) == 0 ||
                req.path.rfind("/api/cancel/", 0) == 0)) {
        std::string tail = req.path.substr(5); // after "/api/"
        size_t slash = tail.find('/');
        std::string action = tail.substr(0, slash);
        std::string id = (slash == std::string::npos) ? "" : tail.substr(slash + 1);
        if (id.empty() || id.find('/') != std::string::npos) {
            status = 400;
            out.set("error", "A valid download ID is required");
        } else {
            engine::Download updated;
            std::string act_err;
            bool ok = false;
            if (action == "pause") ok = engine_.pause_download(id, &updated, &act_err);
            else if (action == "resume") ok = engine_.resume_download(id, &updated, &act_err);
            else if (action == "cancel") ok = engine_.cancel_download(id, &updated, &act_err);
            if (!ok) {
                status = 400;
                out.set("error", act_err.empty() ? "Action failed" : act_err);
            } else {
                out.set("success", true);
                out.set("download", updated.to_json());
            }
        }
    } else {
        status = 404;
        out.set("error", "Endpoint not found");
    }

    write_http_response(s, status, out, cors);
    closesocket(s);
}

} // namespace sdl::bridge
