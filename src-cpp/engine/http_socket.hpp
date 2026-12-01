#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace sdl::engine {

struct ParsedUrl {
    std::string scheme; // "http" or "https"
    std::string host;
    uint16_t port = 80;
    std::string port_str;
    std::string path_and_query; // starts with '/'
};

std::optional<ParsedUrl> parse_url(const std::string& url);
std::string resolve_redirect_url(const ParsedUrl& base, const std::string& location);
std::string url_filename_from_url(const std::string& url);

enum class ProxyType {
    None,
    Http,
    Socks5
};

struct ProxyConfig {
    ProxyType type = ProxyType::None;
    std::string host;
    uint16_t port = 0;
    std::string username;
    std::string password;

    bool enabled() const { return type != ProxyType::None && !host.empty() && port > 0; }
    std::string to_url_string() const;
};

void set_global_proxy(const ProxyConfig& proxy);
ProxyConfig get_global_proxy();
void set_global_user_agent(const std::string& ua);
std::string get_global_user_agent();

struct HttpRequest {
    std::string method = "GET";
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    int connect_timeout_ms = 8000;
    int read_timeout_ms = 20000;
    int max_redirects = 10;
    ProxyConfig proxy;
    bool bypass_global_proxy = false;
};

struct HttpResponse {
    int status_code = 0;
    std::string status_reason;
    std::map<std::string, std::string> headers; // lowercase keys
    std::string final_url;

    std::optional<std::string> header(const std::string& lowercase_name) const;
    bool is_success() const { return status_code >= 200 && status_code < 300; }
};

struct HttpResult {
    bool ok = false;
    bool cancelled = false;
    bool is_connect_error = false;
    bool is_timeout = false;
    std::string error;
    HttpResponse response;
};

using HttpChunkCallback = std::function<bool(const uint8_t* data, size_t len, std::string& err)>;
using HttpHeadersCallback = std::function<bool(const HttpResponse& response, std::string& err)>;

void ensure_winsock_initialized();

// Performs an HTTP/HTTPS request over Winsock2 + SChannel.
// If `on_headers` is provided and returns false, streaming stops cleanly without error (unless err is set).
// If `on_chunk` is provided, body bytes are streamed to it; otherwise buffered into `body_out` (if non-null).
HttpResult http_execute(
    const HttpRequest& req,
    const std::atomic<uint8_t>* control, // nullptr or 0=RUNNING
    const HttpHeadersCallback& on_headers = nullptr,
    const HttpChunkCallback& on_chunk = nullptr,
    std::string* body_out = nullptr);

} // namespace sdl::engine
