#define NOMINMAX
#define SECURITY_WIN32
#include "engine/http_socket.hpp"
#include "core/utf8.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <security.h>
#include <schannel.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <mutex>

namespace sdl::engine {

namespace {
std::mutex g_proxy_mtx;
ProxyConfig g_global_proxy;
std::string g_global_user_agent;
} // namespace

std::string ProxyConfig::to_url_string() const {
    if (!enabled()) return {};
    std::string scheme = (type == ProxyType::Socks5) ? "socks5://" : "http://";
    std::string auth;
    if (!username.empty()) {
        auth = username;
        if (!password.empty()) auth += ":" + password;
        auth += "@";
    }
    return scheme + auth + host + ":" + std::to_string(port);
}

void set_global_proxy(const ProxyConfig& proxy) {
    std::lock_guard<std::mutex> lock(g_proxy_mtx);
    g_global_proxy = proxy;
}

ProxyConfig get_global_proxy() {
    std::lock_guard<std::mutex> lock(g_proxy_mtx);
    return g_global_proxy;
}

void set_global_user_agent(const std::string& ua) {
    std::lock_guard<std::mutex> lock(g_proxy_mtx);
    g_global_user_agent = trim_ascii(ua);
}

std::string get_global_user_agent() {
    std::lock_guard<std::mutex> lock(g_proxy_mtx);
    return g_global_user_agent;
}

void ensure_winsock_initialized() {
    static std::once_flag once;
    std::call_once(once, []() {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
    });
}

std::optional<ParsedUrl> parse_url(const std::string& raw) {
    std::string s = trim_ascii(raw);
    size_t scheme_pos = s.find("://");
    if (scheme_pos == std::string::npos) return std::nullopt;
    std::string scheme = to_lower_ascii(s.substr(0, scheme_pos));
    if (scheme != "http" && scheme != "https") return std::nullopt;

    std::string rest = s.substr(scheme_pos + 3);
    size_t path_pos = rest.find_first_of("/?#");
    std::string authority = (path_pos == std::string::npos) ? rest : rest.substr(0, path_pos);
    std::string path_and_query = (path_pos == std::string::npos) ? "/" : rest.substr(path_pos);
    if (path_and_query.empty() || path_and_query[0] != '/') {
        if (!path_and_query.empty() && (path_and_query[0] == '?' || path_and_query[0] == '#')) {
            path_and_query = "/" + path_and_query;
        } else {
            path_and_query = "/";
        }
    }
    // Strip URL fragment if present
    size_t frag = path_and_query.find('#');
    if (frag != std::string::npos) {
        path_and_query.resize(frag);
    }
    if (path_and_query.empty()) path_and_query = "/";

    // Strip userinfo if present
    size_t at = authority.rfind('@');
    if (at != std::string::npos) {
        authority = authority.substr(at + 1);
    }
    if (authority.empty()) return std::nullopt;

    std::string host;
    std::string port_str;
    uint16_t port = (scheme == "https") ? 443 : 80;

    if (authority[0] == '[') {
        size_t close = authority.find(']');
        if (close == std::string::npos) return std::nullopt;
        host = authority.substr(1, close - 1);
        if (close + 1 < authority.size()) {
            if (authority[close + 1] != ':') return std::nullopt;
            port_str = authority.substr(close + 2);
        }
    } else {
        size_t colon = authority.rfind(':');
        if (colon != std::string::npos) {
            host = authority.substr(0, colon);
            port_str = authority.substr(colon + 1);
        } else {
            host = authority;
        }
    }
    if (host.empty()) return std::nullopt;
    if (!port_str.empty()) {
        int p = std::atoi(port_str.c_str());
        if (p <= 0 || p > 65535) return std::nullopt;
        port = static_cast<uint16_t>(p);
    } else {
        port_str = std::to_string(port);
    }

    ParsedUrl out;
    out.scheme = std::move(scheme);
    out.host = std::move(host);
    out.port = port;
    out.port_str = std::move(port_str);
    out.path_and_query = std::move(path_and_query);
    return out;
}

std::string resolve_redirect_url(const ParsedUrl& base, const std::string& loc_raw) {
    std::string loc = trim_ascii(loc_raw);
    if (loc.empty()) return {};
    std::string lower = to_lower_ascii(loc);
    if (lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0) {
        return loc;
    }
    if (loc.rfind("//", 0) == 0) {
        return base.scheme + ":" + loc;
    }
    bool default_port = (base.scheme == "https" && base.port == 443) ||
                        (base.scheme == "http" && base.port == 80);
    std::string origin = base.scheme + "://" + base.host + (default_port ? "" : ":" + base.port_str);
    if (loc[0] == '/') {
        return origin + loc;
    }
    // Relative path
    std::string base_path = base.path_and_query;
    size_t q = base_path.find('?');
    if (q != std::string::npos) base_path.resize(q);
    size_t slash = base_path.rfind('/');
    std::string dir = (slash == std::string::npos) ? "/" : base_path.substr(0, slash + 1);
    return origin + dir + loc;
}

std::string url_filename_from_url(const std::string& url) {
    auto parsed = parse_url(url);
    if (!parsed) return "download";
    std::string path = parsed->path_and_query;
    size_t q = path.find('?');
    if (q != std::string::npos) path.resize(q);
    while (!path.empty() && path.back() == '/') path.pop_back();
    size_t slash = path.rfind('/');
    std::string last = (slash == std::string::npos) ? path : path.substr(slash + 1);
    if (last.empty()) return "download";
    std::string decoded = percent_decode(last);
    return decoded.empty() ? "download" : decoded;
}

std::optional<std::string> HttpResponse::header(const std::string& lowercase_name) const {
    auto it = headers.find(lowercase_name);
    if (it == headers.end()) return std::nullopt;
    return it->second;
}

namespace {

bool is_cancelled(const std::atomic<uint8_t>* control) {
    return control != nullptr && control->load(std::memory_order_seq_cst) != 0;
}

class SocketStream {
public:
    ~SocketStream() { close(); }

    bool connect_host(const std::string& host, const std::string& port_str, bool use_tls,
                      int connect_timeout_ms, int read_timeout_ms,
                      const std::atomic<uint8_t>* control,
                      const ProxyConfig& proxy,
                      bool& timed_out, bool& cancelled, std::string& err) {
        ensure_winsock_initialized();
        timed_out = false;
        cancelled = false;
        read_timeout_ms_ = read_timeout_ms;
        use_tls_ = use_tls;

        bool using_proxy = proxy.enabled();
        std::string connect_addr_host = using_proxy ? proxy.host : host;
        std::string connect_addr_port = using_proxy ? std::to_string(proxy.port) : port_str;

        addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_protocol = IPPROTO_TCP;

        addrinfo* res = nullptr;
        int gai = getaddrinfo(connect_addr_host.c_str(), connect_addr_port.c_str(), &hints, &res);
        if (gai != 0 || !res) {
            err = "DNS lookup failed for " + connect_addr_host;
            return false;
        }

        std::string last_err = "Could not connect to " + connect_addr_host;
        bool any_timeout = false;
        SOCKET connected = INVALID_SOCKET;

        for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
            if (is_cancelled(control)) {
                cancelled = true;
                break;
            }
            SOCKET s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (s == INVALID_SOCKET) {
                last_err = "socket() failed: " + std::to_string(WSAGetLastError());
                continue;
            }

            // Set non-blocking for connect timeout + cancellation polling
            u_long nonblock = 1;
            ioctlsocket(s, FIONBIO, &nonblock);

            int rc = ::connect(s, p->ai_addr, static_cast<int>(p->ai_addrlen));
            if (rc == SOCKET_ERROR) {
                int wsa_err = WSAGetLastError();
                if (wsa_err != WSAEWOULDBLOCK && wsa_err != WSAEINPROGRESS) {
                    last_err = "connect() failed: " + std::to_string(wsa_err);
                    closesocket(s);
                    continue;
                }
                auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(connect_timeout_ms);
                bool ok = false;
                while (true) {
                    if (is_cancelled(control)) {
                        cancelled = true;
                        break;
                    }
                    auto now = std::chrono::steady_clock::now();
                    if (now >= deadline) {
                        any_timeout = true;
                        last_err = "Connection timed out";
                        break;
                    }
                    long long rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
                    long long step_ms = std::min<long long>(rem_ms, 100);
                    fd_set writefds, exceptfds;
                    FD_ZERO(&writefds);
                    FD_ZERO(&exceptfds);
                    FD_SET(s, &writefds);
                    FD_SET(s, &exceptfds);
                    timeval tv{};
                    tv.tv_sec = static_cast<long>(step_ms / 1000);
                    tv.tv_usec = static_cast<long>((step_ms % 1000) * 1000);
                    int sel = select(0, nullptr, &writefds, &exceptfds, &tv);
                    if (sel > 0) {
                        int so_err = 0;
                        int so_len = sizeof(so_err);
                        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &so_len);
                        if (so_err == 0 && FD_ISSET(s, &writefds)) {
                            ok = true;
                        } else {
                            last_err = "connect() failed: " + std::to_string(so_err);
                        }
                        break;
                    } else if (sel < 0) {
                        last_err = "select() failed during connect";
                        break;
                    }
                }
                if (!ok) {
                    closesocket(s);
                    if (cancelled) break;
                    continue;
                }
            }

            // Keep non-blocking so recv/send can check cancellation & timeouts with select()
            int nodelay = 1;
            setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
            connected = s;
            break;
        }
        freeaddrinfo(res);

        if (cancelled) {
            if (connected != INVALID_SOCKET) closesocket(connected);
            return false;
        }
        if (connected == INVALID_SOCKET) {
            timed_out = any_timeout;
            err = last_err;
            return false;
        }
        sock_ = connected;

        if (using_proxy && proxy.type == ProxyType::Socks5) {
            uint16_t target_port = static_cast<uint16_t>(std::atoi(port_str.c_str()));
            if (!socks5_tunnel(host, target_port, proxy, control, timed_out, cancelled, err)) {
                close();
                return false;
            }
        } else if (using_proxy && proxy.type == ProxyType::Http && use_tls_) {
            if (!http_connect_tunnel(host, port_str, proxy, control, timed_out, cancelled, err)) {
                close();
                return false;
            }
        }

        if (use_tls_) {
            if (!tls_handshake(host, control, timed_out, cancelled, err)) {
                close();
                return false;
            }
        }
        return true;
    }

    bool raw_recv_exact(uint8_t* dst, size_t n, const std::atomic<uint8_t>* control,
                        bool& timed_out, bool& cancelled, std::string& err) {
        size_t got = 0;
        while (got < n) {
            int r = raw_recv_some(dst + got, n - got, control, timed_out, cancelled, err);
            if (r < 0) return false;
            if (r == 0) {
                err = "Proxy closed connection unexpectedly";
                return false;
            }
            got += static_cast<size_t>(r);
        }
        return true;
    }

    bool socks5_tunnel(const std::string& target_host, uint16_t target_port,
                       const ProxyConfig& proxy, const std::atomic<uint8_t>* control,
                       bool& timed_out, bool& cancelled, std::string& err) {
        if (target_host.size() > 255) {
            err = "Hostname too long for SOCKS5";
            return false;
        }
        std::vector<uint8_t> greet;
        greet.push_back(0x05);
        if (!proxy.username.empty()) {
            greet.push_back(0x02);
            greet.push_back(0x00);
            greet.push_back(0x02);
        } else {
            greet.push_back(0x01);
            greet.push_back(0x00);
        }
        if (!raw_send_all(greet.data(), greet.size(), control, timed_out, cancelled, err)) return false;

        uint8_t choice[2]{};
        if (!raw_recv_exact(choice, 2, control, timed_out, cancelled, err)) return false;
        if (choice[0] != 0x05 || choice[1] == 0xFF) {
            err = "SOCKS5 proxy rejected authentication methods";
            return false;
        }
        if (choice[1] == 0x02) {
            if (proxy.username.size() > 255 || proxy.password.size() > 255) {
                err = "SOCKS5 credentials exceed 255 bytes";
                return false;
            }
            std::vector<uint8_t> auth;
            auth.push_back(0x01);
            auth.push_back(static_cast<uint8_t>(proxy.username.size()));
            auth.insert(auth.end(), proxy.username.begin(), proxy.username.end());
            auth.push_back(static_cast<uint8_t>(proxy.password.size()));
            auth.insert(auth.end(), proxy.password.begin(), proxy.password.end());
            if (!raw_send_all(auth.data(), auth.size(), control, timed_out, cancelled, err)) return false;
            uint8_t aresp[2]{};
            if (!raw_recv_exact(aresp, 2, control, timed_out, cancelled, err)) return false;
            if (aresp[1] != 0x00) {
                err = "SOCKS5 username/password authentication failed";
                return false;
            }
        }

        std::vector<uint8_t> req;
        req.push_back(0x05);
        req.push_back(0x01); // CONNECT
        req.push_back(0x00);
        req.push_back(0x03); // DOMAINNAME
        req.push_back(static_cast<uint8_t>(target_host.size()));
        req.insert(req.end(), target_host.begin(), target_host.end());
        req.push_back(static_cast<uint8_t>((target_port >> 8) & 0xFF));
        req.push_back(static_cast<uint8_t>(target_port & 0xFF));
        if (!raw_send_all(req.data(), req.size(), control, timed_out, cancelled, err)) return false;

        uint8_t rep[4]{};
        if (!raw_recv_exact(rep, 4, control, timed_out, cancelled, err)) return false;
        if (rep[0] != 0x05 || rep[1] != 0x00) {
            err = "SOCKS5 CONNECT failed (code " + std::to_string(rep[1]) + ")";
            return false;
        }
        uint8_t skip[260]{};
        if (rep[3] == 0x01) {
            if (!raw_recv_exact(skip, 6, control, timed_out, cancelled, err)) return false;
        } else if (rep[3] == 0x03) {
            uint8_t dlen = 0;
            if (!raw_recv_exact(&dlen, 1, control, timed_out, cancelled, err)) return false;
            if (!raw_recv_exact(skip, static_cast<size_t>(dlen) + 2, control, timed_out, cancelled, err)) return false;
        } else if (rep[3] == 0x04) {
            if (!raw_recv_exact(skip, 18, control, timed_out, cancelled, err)) return false;
        }
        return true;
    }

    bool http_connect_tunnel(const std::string& target_host, const std::string& port_str,
                             const ProxyConfig& proxy, const std::atomic<uint8_t>* control,
                             bool& timed_out, bool& cancelled, std::string& err) {
        std::string authority = target_host + ":" + port_str;
        std::string req = "CONNECT " + authority + " HTTP/1.1\r\nHost: " + authority + "\r\n";
        if (!proxy.username.empty()) {
            req += "Proxy-Authorization: Basic " + base64_encode(proxy.username + ":" + proxy.password) + "\r\n";
        }
        req += "Proxy-Connection: keep-alive\r\n\r\n";
        if (!raw_send_all(req.data(), req.size(), control, timed_out, cancelled, err)) return false;

        std::string buf;
        while (buf.find("\r\n\r\n") == std::string::npos) {
            uint8_t tmp[1024];
            int r = raw_recv_some(tmp, sizeof(tmp), control, timed_out, cancelled, err);
            if (r < 0) return false;
            if (r == 0) {
                err = "HTTP proxy closed connection during CONNECT";
                return false;
            }
            buf.append(reinterpret_cast<const char*>(tmp), static_cast<size_t>(r));
            if (buf.size() > 16384) {
                err = "HTTP proxy CONNECT response too large";
                return false;
            }
        }
        size_t hdr_end = buf.find("\r\n\r\n");
        size_t sp = buf.find(' ');
        int code = (sp != std::string::npos) ? std::atoi(buf.c_str() + sp + 1) : 0;
        if (code < 200 || code >= 300) {
            err = "HTTP proxy CONNECT failed (HTTP " + std::to_string(code) + ")";
            return false;
        }
        if (hdr_end + 4 < buf.size()) {
            tls_cipher_.insert(tls_cipher_.end(), buf.begin() + static_cast<ptrdiff_t>(hdr_end + 4), buf.end());
        }
        return true;
    }

    bool send_all(const void* data, size_t len, const std::atomic<uint8_t>* control,
                  bool& timed_out, bool& cancelled, std::string& err) {
        if (!use_tls_) {
            return raw_send_all(data, len, control, timed_out, cancelled, err);
        }
        const auto* ptr = static_cast<const uint8_t*>(data);
        size_t remaining = len;
        size_t max_msg = stream_sizes_.cbMaximumMessage > 0 ? stream_sizes_.cbMaximumMessage : 16384;
        std::vector<uint8_t> packet(stream_sizes_.cbHeader + max_msg + stream_sizes_.cbTrailer);

        while (remaining > 0) {
            size_t chunk = std::min(remaining, max_msg);
            std::memcpy(packet.data() + stream_sizes_.cbHeader, ptr, chunk);

            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_STREAM_HEADER;
            bufs[0].cbBuffer = stream_sizes_.cbHeader;
            bufs[0].pvBuffer = packet.data();

            bufs[1].BufferType = SECBUFFER_DATA;
            bufs[1].cbBuffer = static_cast<unsigned long>(chunk);
            bufs[1].pvBuffer = packet.data() + stream_sizes_.cbHeader;

            bufs[2].BufferType = SECBUFFER_STREAM_TRAILER;
            bufs[2].cbBuffer = stream_sizes_.cbTrailer;
            bufs[2].pvBuffer = packet.data() + stream_sizes_.cbHeader + chunk;

            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{SECBUFFER_VERSION, 4, bufs};
            SECURITY_STATUS st = EncryptMessage(&ctxt_, 0, &desc, 0);
            if (FAILED(st)) {
                err = "TLS EncryptMessage failed";
                return false;
            }
            size_t total_out = bufs[0].cbBuffer + bufs[1].cbBuffer + bufs[2].cbBuffer;
            if (!raw_send_all(packet.data(), total_out, control, timed_out, cancelled, err)) {
                return false;
            }
            ptr += chunk;
            remaining -= chunk;
        }
        return true;
    }

    // Reads plaintext bytes; returns >0 bytes, 0 on clean EOF, -1 on error/timeout/cancelled.
    int recv_some(uint8_t* dst, size_t cap, const std::atomic<uint8_t>* control,
                  bool& timed_out, bool& cancelled, std::string& err) {
        timed_out = false;
        cancelled = false;
        if (!use_tls_) {
            return raw_recv_some(dst, cap, control, timed_out, cancelled, err);
        }

        if (!tls_plain_.empty()) {
            size_t n = std::min(cap, tls_plain_.size());
            std::memcpy(dst, tls_plain_.data(), n);
            tls_plain_.erase(tls_plain_.begin(), tls_plain_.begin() + static_cast<ptrdiff_t>(n));
            return static_cast<int>(n);
        }
        if (tls_eof_) return 0;

        while (true) {
            if (is_cancelled(control)) {
                cancelled = true;
                return -1;
            }
            if (!tls_cipher_.empty()) {
                SecBuffer bufs[4]{};
                bufs[0].BufferType = SECBUFFER_DATA;
                bufs[0].cbBuffer = static_cast<unsigned long>(tls_cipher_.size());
                bufs[0].pvBuffer = tls_cipher_.data();
                bufs[1].BufferType = SECBUFFER_EMPTY;
                bufs[2].BufferType = SECBUFFER_EMPTY;
                bufs[3].BufferType = SECBUFFER_EMPTY;

                SecBufferDesc desc{SECBUFFER_VERSION, 4, bufs};
                SECURITY_STATUS st = DecryptMessage(&ctxt_, &desc, 0, nullptr);
                if (st == SEC_E_OK || st == SEC_I_RENEGOTIATE) {
                    const uint8_t* plain_ptr = nullptr;
                    size_t plain_len = 0;
                    const uint8_t* extra_ptr = nullptr;
                    size_t extra_len = 0;
                    for (int i = 0; i < 4; ++i) {
                        if (bufs[i].BufferType == SECBUFFER_DATA && bufs[i].cbBuffer > 0) {
                            plain_ptr = static_cast<const uint8_t*>(bufs[i].pvBuffer);
                            plain_len = bufs[i].cbBuffer;
                        } else if (bufs[i].BufferType == SECBUFFER_EXTRA && bufs[i].cbBuffer > 0) {
                            extra_ptr = static_cast<const uint8_t*>(bufs[i].pvBuffer);
                            extra_len = bufs[i].cbBuffer;
                        }
                    }
                    if (plain_len > 0) {
                        tls_plain_.insert(tls_plain_.end(), plain_ptr, plain_ptr + plain_len);
                    }
                    if (extra_len > 0 && extra_ptr) {
                        std::vector<uint8_t> rem(extra_ptr, extra_ptr + extra_len);
                        tls_cipher_ = std::move(rem);
                    } else {
                        tls_cipher_.clear();
                    }
                    if (st == SEC_I_RENEGOTIATE) {
                        if (!tls_renegotiate(control, timed_out, cancelled, err)) return -1;
                    }
                    if (!tls_plain_.empty()) {
                        size_t n = std::min(cap, tls_plain_.size());
                        std::memcpy(dst, tls_plain_.data(), n);
                        tls_plain_.erase(tls_plain_.begin(), tls_plain_.begin() + static_cast<ptrdiff_t>(n));
                        return static_cast<int>(n);
                    }
                    continue;
                } else if (st == SEC_I_CONTEXT_EXPIRED) {
                    tls_eof_ = true;
                    return 0;
                } else if (st != SEC_E_INCOMPLETE_MESSAGE) {
                    err = "TLS DecryptMessage failed (0x" + to_hex(static_cast<uint32_t>(st)) + ")";
                    return -1;
                }
            }

            uint8_t tmp[16384];
            int r = raw_recv_some(tmp, sizeof(tmp), control, timed_out, cancelled, err);
            if (r < 0) return -1;
            if (r == 0) {
                tls_eof_ = true;
                return 0;
            }
            tls_cipher_.insert(tls_cipher_.end(), tmp, tmp + r);
        }
    }

    void close() {
        if (has_ctxt_) {
            DeleteSecurityContext(&ctxt_);
            has_ctxt_ = false;
        }
        if (has_cred_) {
            FreeCredentialsHandle(&cred_);
            has_cred_ = false;
        }
        if (sock_ != INVALID_SOCKET) {
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
        }
        tls_cipher_.clear();
        tls_plain_.clear();
        tls_eof_ = false;
    }

private:
    SOCKET sock_ = INVALID_SOCKET;
    int read_timeout_ms_ = 20000;
    bool use_tls_ = false;
    CredHandle cred_{};
    bool has_cred_ = false;
    CtxtHandle ctxt_{};
    bool has_ctxt_ = false;
    SecPkgContext_StreamSizes stream_sizes_{};
    std::wstring target_host_w_;
    std::vector<uint8_t> tls_cipher_;
    std::vector<uint8_t> tls_plain_;
    bool tls_eof_ = false;

    static std::string to_hex(uint32_t v) {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%08x", v);
        return buf;
    }

    bool raw_send_all(const void* data, size_t len, const std::atomic<uint8_t>* control,
                      bool& timed_out, bool& cancelled, std::string& err) {
        const auto* ptr = static_cast<const char*>(data);
        size_t remaining = len;
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(read_timeout_ms_);
        while (remaining > 0) {
            if (is_cancelled(control)) {
                cancelled = true;
                return false;
            }
            int sent = ::send(sock_, ptr, static_cast<int>(std::min<size_t>(remaining, 65536)), 0);
            if (sent > 0) {
                ptr += sent;
                remaining -= static_cast<size_t>(sent);
                deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(read_timeout_ms_);
                continue;
            }
            int wsa = WSAGetLastError();
            if (sent == 0 || (wsa != WSAEWOULDBLOCK && wsa != WSAEINTR)) {
                err = "Socket send failed: " + std::to_string(wsa);
                return false;
            }
            auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                timed_out = true;
                err = "Socket send timed out";
                return false;
            }
            long long rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            long long step = std::min<long long>(rem_ms, 100);
            fd_set wfds;
            FD_ZERO(&wfds);
            FD_SET(sock_, &wfds);
            timeval tv{static_cast<long>(step / 1000), static_cast<long>((step % 1000) * 1000)};
            select(0, nullptr, &wfds, nullptr, &tv);
        }
        return true;
    }

    int raw_recv_some(uint8_t* dst, size_t cap, const std::atomic<uint8_t>* control,
                      bool& timed_out, bool& cancelled, std::string& err) {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(read_timeout_ms_);
        while (true) {
            if (is_cancelled(control)) {
                cancelled = true;
                return -1;
            }
            int got = ::recv(sock_, reinterpret_cast<char*>(dst), static_cast<int>(std::min<size_t>(cap, 65536)), 0);
            if (got > 0) return got;
            if (got == 0) return 0;
            int wsa = WSAGetLastError();
            if (wsa != WSAEWOULDBLOCK && wsa != WSAEINTR) {
                err = "Socket recv failed: " + std::to_string(wsa);
                return -1;
            }
            auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                timed_out = true;
                err = "Socket read timed out";
                return -1;
            }
            long long rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            long long step = std::min<long long>(rem_ms, 100);
            fd_set rfds;
            FD_ZERO(&rfds);
            FD_SET(sock_, &rfds);
            timeval tv{static_cast<long>(step / 1000), static_cast<long>((step % 1000) * 1000)};
            select(0, &rfds, nullptr, nullptr, &tv);
        }
    }

    bool tls_handshake(const std::string& host, const std::atomic<uint8_t>* control,
                       bool& timed_out, bool& cancelled, std::string& err) {
        SCHANNEL_CRED cred_cfg{};
        cred_cfg.dwVersion = SCHANNEL_CRED_VERSION;
        cred_cfg.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO | SCH_CRED_AUTO_CRED_VALIDATION;

        TimeStamp expiry{};
        SECURITY_STATUS st = AcquireCredentialsHandleW(
            nullptr, const_cast<LPWSTR>(UNISP_NAME_W), SECPKG_CRED_OUTBOUND,
            nullptr, &cred_cfg, nullptr, nullptr, &cred_, &expiry);
        if (FAILED(st)) {
            err = "AcquireCredentialsHandleW failed (0x" + to_hex(static_cast<uint32_t>(st)) + ")";
            return false;
        }
        has_cred_ = true;
        target_host_w_ = utf8_to_wide(host);

        DWORD sspi_flags = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT |
                           ISC_REQ_CONFIDENTIALITY | ISC_RET_EXTENDED_ERROR |
                           ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;

        SecBuffer out_buf{0, SECBUFFER_TOKEN, nullptr};
        SecBufferDesc out_desc{SECBUFFER_VERSION, 1, &out_buf};
        DWORD out_flags = 0;

        st = InitializeSecurityContextW(
            &cred_, nullptr, const_cast<LPWSTR>(target_host_w_.c_str()), sspi_flags,
            0, SECURITY_NATIVE_DREP, nullptr, 0, &ctxt_, &out_desc, &out_flags, &expiry);
        if (st != SEC_I_CONTINUE_NEEDED) {
            if (out_buf.pvBuffer) FreeContextBuffer(out_buf.pvBuffer);
            err = "Initial TLS handshake failed (0x" + to_hex(static_cast<uint32_t>(st)) + ")";
            return false;
        }
        has_ctxt_ = true;

        if (out_buf.cbBuffer > 0 && out_buf.pvBuffer) {
            bool ok = raw_send_all(out_buf.pvBuffer, out_buf.cbBuffer, control, timed_out, cancelled, err);
            FreeContextBuffer(out_buf.pvBuffer);
            if (!ok) return false;
        }

        return tls_handshake_loop(control, timed_out, cancelled, err);
    }

    bool tls_renegotiate(const std::atomic<uint8_t>* control,
                         bool& timed_out, bool& cancelled, std::string& err) {
        return tls_handshake_loop(control, timed_out, cancelled, err);
    }

    bool tls_handshake_loop(const std::atomic<uint8_t>* control,
                            bool& timed_out, bool& cancelled, std::string& err) {
        DWORD sspi_flags = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT |
                           ISC_REQ_CONFIDENTIALITY | ISC_RET_EXTENDED_ERROR |
                           ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM;
        SECURITY_STATUS st = SEC_I_CONTINUE_NEEDED;
        TimeStamp expiry{};

        while (st == SEC_I_CONTINUE_NEEDED || st == SEC_E_INCOMPLETE_MESSAGE) {
            if (tls_cipher_.empty() || st == SEC_E_INCOMPLETE_MESSAGE) {
                uint8_t tmp[16384];
                int r = raw_recv_some(tmp, sizeof(tmp), control, timed_out, cancelled, err);
                if (r < 0) return false;
                if (r == 0) {
                    err = "Remote server closed connection during TLS handshake";
                    return false;
                }
                tls_cipher_.insert(tls_cipher_.end(), tmp, tmp + r);
            }

            SecBuffer in_bufs[2]{};
            in_bufs[0].BufferType = SECBUFFER_TOKEN;
            in_bufs[0].cbBuffer = static_cast<unsigned long>(tls_cipher_.size());
            in_bufs[0].pvBuffer = tls_cipher_.data();
            in_bufs[1].BufferType = SECBUFFER_EMPTY;
            SecBufferDesc in_desc{SECBUFFER_VERSION, 2, in_bufs};

            SecBuffer out_bufs[1]{};
            out_bufs[0].BufferType = SECBUFFER_TOKEN;
            out_bufs[0].cbBuffer = 0;
            out_bufs[0].pvBuffer = nullptr;
            SecBufferDesc out_desc{SECBUFFER_VERSION, 1, out_bufs};
            DWORD out_flags = 0;

            st = InitializeSecurityContextW(
                &cred_, &ctxt_, const_cast<LPWSTR>(target_host_w_.c_str()), sspi_flags,
                0, SECURITY_NATIVE_DREP, &in_desc, 0, nullptr, &out_desc, &out_flags, &expiry);

            if (out_bufs[0].cbBuffer > 0 && out_bufs[0].pvBuffer) {
                bool ok = raw_send_all(out_bufs[0].pvBuffer, out_bufs[0].cbBuffer, control, timed_out, cancelled, err);
                FreeContextBuffer(out_bufs[0].pvBuffer);
                if (!ok) return false;
            }

            if (st == SEC_E_INCOMPLETE_MESSAGE) {
                continue;
            }
            if (st == SEC_I_COMPLETE_NEEDED || st == SEC_I_COMPLETE_AND_CONTINUE) {
                CompleteAuthToken(&ctxt_, &out_desc);
            }
            if (FAILED(st)) {
                err = "TLS handshake failed (0x" + to_hex(static_cast<uint32_t>(st)) + ")";
                return false;
            }

            if (in_bufs[1].BufferType == SECBUFFER_EXTRA && in_bufs[1].cbBuffer > 0) {
                size_t extra = in_bufs[1].cbBuffer;
                std::vector<uint8_t> rem(tls_cipher_.end() - static_cast<ptrdiff_t>(extra), tls_cipher_.end());
                tls_cipher_ = std::move(rem);
            } else {
                tls_cipher_.clear();
            }

            if (st == SEC_E_OK) break;
        }

        if (FAILED(QueryContextAttributesW(&ctxt_, SECPKG_ATTR_STREAM_SIZES, &stream_sizes_))) {
            err = "QueryContextAttributesW(STREAM_SIZES) failed";
            return false;
        }
        return true;
    }
};

bool parse_http_headers(const std::string& header_block, HttpResponse& resp, std::string& err) {
    size_t pos = 0;
    size_t eol = header_block.find("\r\n");
    std::string status_line = (eol == std::string::npos) ? header_block : header_block.substr(0, eol);
    if (status_line.rfind("HTTP/", 0) != 0) {
        err = "Invalid HTTP status line";
        return false;
    }
    size_t sp1 = status_line.find(' ');
    if (sp1 == std::string::npos) {
        err = "Missing HTTP status code";
        return false;
    }
    size_t sp2 = status_line.find(' ', sp1 + 1);
    std::string code_str = (sp2 == std::string::npos)
        ? status_line.substr(sp1 + 1)
        : status_line.substr(sp1 + 1, sp2 - sp1 - 1);
    resp.status_code = std::atoi(code_str.c_str());
    resp.status_reason = (sp2 == std::string::npos) ? "" : trim_ascii(status_line.substr(sp2 + 1));

    if (eol == std::string::npos) return true;
    pos = eol + 2;
    while (pos < header_block.size()) {
        size_t next = header_block.find("\r\n", pos);
        std::string line = (next == std::string::npos)
            ? header_block.substr(pos)
            : header_block.substr(pos, next - pos);
        if (!line.empty()) {
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string name = to_lower_ascii(trim_ascii(line.substr(0, colon)));
                std::string val = trim_ascii(line.substr(colon + 1));
                resp.headers[name] = val;
            }
        }
        if (next == std::string::npos) break;
        pos = next + 2;
    }
    return true;
}

bool emit_data(const uint8_t* data, size_t len, const HttpChunkCallback& on_chunk,
               std::string* body_out, std::string& err) {
    if (len == 0) return true;
    if (on_chunk) {
        return on_chunk(data, len, err);
    }
    if (body_out) {
        body_out->append(reinterpret_cast<const char*>(data), len);
    }
    return true;
}

bool stream_chunked_body(SocketStream& sock, std::vector<uint8_t>& initial,
                         const std::atomic<uint8_t>* control,
                         const HttpChunkCallback& on_chunk, std::string* body_out,
                         bool& timed_out, bool& cancelled, std::string& err) {
    std::vector<uint8_t> buf = std::move(initial);
    auto fill_more = [&]() -> int {
        uint8_t tmp[16384];
        int r = sock.recv_some(tmp, sizeof(tmp), control, timed_out, cancelled, err);
        if (r > 0) buf.insert(buf.end(), tmp, tmp + r);
        return r;
    };

    while (true) {
        // Wait for chunk size line ending in \r\n
        size_t crlf = std::string::npos;
        while (true) {
            for (size_t i = 0; i + 1 < buf.size(); ++i) {
                if (buf[i] == '\r' && buf[i + 1] == '\n') {
                    crlf = i;
                    break;
                }
            }
            if (crlf != std::string::npos) break;
            if (buf.size() > 8192) {
                err = "Chunk size header too large";
                return false;
            }
            int r = fill_more();
            if (r < 0) return false;
            if (r == 0) {
                err = "Unexpected EOF in chunked HTTP stream";
                return false;
            }
        }

        std::string size_line(reinterpret_cast<const char*>(buf.data()), crlf);
        size_t semi = size_line.find(';');
        if (semi != std::string::npos) size_line.resize(semi);
        size_line = trim_ascii(size_line);
        if (size_line.empty()) {
            err = "Malformed HTTP chunk size";
            return false;
        }
        char* endptr = nullptr;
        unsigned long long chunk_size = std::strtoull(size_line.c_str(), &endptr, 16);
        if (endptr == size_line.c_str() || *endptr != '\0') {
            err = "Invalid hexadecimal HTTP chunk size";
            return false;
        }
        buf.erase(buf.begin(), buf.begin() + static_cast<ptrdiff_t>(crlf + 2));

        if (chunk_size == 0) {
            return true;
        }

        uint64_t remaining = chunk_size;
        while (remaining > 0) {
            if (!buf.empty()) {
                size_t take = static_cast<size_t>(std::min<uint64_t>(remaining, buf.size()));
                if (!emit_data(buf.data(), take, on_chunk, body_out, err)) return false;
                buf.erase(buf.begin(), buf.begin() + static_cast<ptrdiff_t>(take));
                remaining -= take;
                continue;
            }
            int r = fill_more();
            if (r < 0) return false;
            if (r == 0) {
                err = "Truncated HTTP chunk";
                return false;
            }
        }

        // Consume trailing \r\n after chunk payload
        while (buf.size() < 2) {
            int r = fill_more();
            if (r < 0) return false;
            if (r == 0) {
                err = "Missing CRLF after HTTP chunk";
                return false;
            }
        }
        if (buf[0] != '\r' || buf[1] != '\n') {
            err = "Malformed CRLF after HTTP chunk";
            return false;
        }
        buf.erase(buf.begin(), buf.begin() + 2);
    }
}

} // namespace

HttpResult http_execute(
    const HttpRequest& req,
    const std::atomic<uint8_t>* control,
    const HttpHeadersCallback& on_headers,
    const HttpChunkCallback& on_chunk,
    std::string* body_out) {
    HttpResult result;
    if (body_out) body_out->clear();

    std::string current_url = req.url;
    for (int hop = 0; hop <= req.max_redirects; ++hop) {
        if (is_cancelled(control)) {
            result.cancelled = true;
            return result;
        }
        auto parsed = parse_url(current_url);
        if (!parsed) {
            result.error = "Invalid URL: " + current_url;
            return result;
        }

        SocketStream sock;
        bool timed_out = false;
        bool cancelled = false;
        std::string err;
        bool use_tls = (parsed->scheme == "https");

        ProxyConfig active_proxy = req.proxy.enabled()
            ? req.proxy
            : (req.bypass_global_proxy ? ProxyConfig{} : get_global_proxy());
        std::string lower_host = to_lower_ascii(parsed->host);
        if (lower_host == "127.0.0.1" || lower_host == "localhost" || lower_host == "::1") {
            active_proxy.type = ProxyType::None;
        }

        if (!sock.connect_host(parsed->host, parsed->port_str, use_tls,
                               req.connect_timeout_ms, req.read_timeout_ms,
                               control, active_proxy, timed_out, cancelled, err)) {
            result.cancelled = cancelled;
            result.is_timeout = timed_out;
            result.is_connect_error = !cancelled;
            result.error = err;
            return result;
        }

        bool default_port = (use_tls && parsed->port == 443) || (!use_tls && parsed->port == 80);
        std::string host_header = default_port ? parsed->host : (parsed->host + ":" + parsed->port_str);
        bool plain_http_proxy = active_proxy.enabled() && active_proxy.type == ProxyType::Http && !use_tls;
        std::string req_target = plain_http_proxy
            ? ("http://" + host_header + parsed->path_and_query)
            : parsed->path_and_query;

        std::string wire;
        wire.reserve(512);
        wire += req.method + " " + req_target + " HTTP/1.1\r\n";
        wire += "Host: " + host_header + "\r\n";
        wire += "Connection: close\r\n";
        if (plain_http_proxy && !active_proxy.username.empty()) {
            wire += "Proxy-Authorization: Basic " + base64_encode(active_proxy.username + ":" + active_proxy.password) + "\r\n";
        }

        bool has_ua = false;
        bool has_accept_enc = false;
        for (const auto& [k, v] : req.headers) {
            std::string kl = to_lower_ascii(k);
            if (kl == "host" || kl == "connection") continue;
            if (kl == "user-agent") has_ua = true;
            if (kl == "accept-encoding") has_accept_enc = true;
            wire += k + ": " + v + "\r\n";
        }
        if (!has_ua) {
            std::string gua = get_global_user_agent();
            wire += "User-Agent: " + (gua.empty() ? std::string("Syntax Downloader/2.0") : gua) + "\r\n";
        }
        if (!has_accept_enc) wire += "Accept-Encoding: identity\r\n";
        wire += "\r\n";

        if (!sock.send_all(wire.data(), wire.size(), control, timed_out, cancelled, err)) {
            result.cancelled = cancelled;
            result.is_timeout = timed_out;
            result.error = err;
            return result;
        }

        // Read response headers
        std::vector<uint8_t> raw;
        size_t header_end = std::string::npos;
        while (true) {
            if (raw.size() >= 4) {
                for (size_t i = 0; i + 3 < raw.size(); ++i) {
                    if (raw[i] == '\r' && raw[i + 1] == '\n' && raw[i + 2] == '\r' && raw[i + 3] == '\n') {
                        header_end = i;
                        break;
                    }
                }
            }
            if (header_end != std::string::npos) break;
            if (raw.size() > 64 * 1024) {
                result.error = "HTTP response headers too large";
                return result;
            }
            uint8_t tmp[4096];
            int r = sock.recv_some(tmp, sizeof(tmp), control, timed_out, cancelled, err);
            if (r < 0) {
                result.cancelled = cancelled;
                result.is_timeout = timed_out;
                result.error = err;
                return result;
            }
            if (r == 0) {
                result.error = "Server closed connection before sending HTTP headers";
                return result;
            }
            raw.insert(raw.end(), tmp, tmp + r);
        }

        HttpResponse resp;
        resp.final_url = current_url;
        std::string header_text(reinterpret_cast<const char*>(raw.data()), header_end);
        if (!parse_http_headers(header_text, resp, err)) {
            result.error = err;
            return result;
        }

        int code = resp.status_code;
        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
            auto loc = resp.header("location");
            if (loc && !loc->empty() && hop < req.max_redirects) {
                std::string next_url = resolve_redirect_url(*parsed, *loc);
                if (!next_url.empty()) {
                    current_url = next_url;
                    continue;
                }
            }
        }

        result.response = resp;
        if (on_headers) {
            std::string cb_err;
            if (!on_headers(result.response, cb_err)) {
                if (!cb_err.empty()) {
                    result.error = cb_err;
                    return result;
                }
                result.ok = true;
                return result;
            }
        }

        if (!on_chunk && !body_out) {
            result.ok = true;
            return result;
        }

        std::vector<uint8_t> initial_body(raw.begin() + static_cast<ptrdiff_t>(header_end + 4), raw.end());
        auto te = resp.header("transfer-encoding");
        bool is_chunked = te && to_lower_ascii(*te).find("chunked") != std::string::npos;
        if (is_chunked) {
            if (!stream_chunked_body(sock, initial_body, control, on_chunk, body_out, timed_out, cancelled, err)) {
                result.cancelled = cancelled;
                result.is_timeout = timed_out;
                result.error = err;
                return result;
            }
            result.ok = true;
            return result;
        }

        std::optional<uint64_t> content_len;
        if (auto cl = resp.header("content-length")) {
            char* endptr = nullptr;
            unsigned long long v = std::strtoull(cl->c_str(), &endptr, 10);
            if (endptr != cl->c_str()) content_len = static_cast<uint64_t>(v);
        }

        uint64_t received = 0;
        if (!initial_body.empty()) {
            size_t take = initial_body.size();
            if (content_len && take > *content_len) take = static_cast<size_t>(*content_len);
            if (!emit_data(initial_body.data(), take, on_chunk, body_out, err)) {
                result.error = err;
                return result;
            }
            received += take;
        }

        while (!content_len || received < *content_len) {
            uint8_t tmp[32768];
            int r = sock.recv_some(tmp, sizeof(tmp), control, timed_out, cancelled, err);
            if (r < 0) {
                result.cancelled = cancelled;
                result.is_timeout = timed_out;
                result.error = err;
                return result;
            }
            if (r == 0) break;
            size_t take = static_cast<size_t>(r);
            if (content_len && received + take > *content_len) {
                take = static_cast<size_t>(*content_len - received);
            }
            if (!emit_data(tmp, take, on_chunk, body_out, err)) {
                result.error = err;
                return result;
            }
            received += take;
        }

        if (content_len && received < *content_len) {
            result.error = "Incomplete HTTP response body (" + std::to_string(received) +
                           " of " + std::to_string(*content_len) + " bytes)";
            return result;
        }

        result.ok = true;
        return result;
    }

    result.error = "Too many HTTP redirects";
    return result;
}

} // namespace sdl::engine
