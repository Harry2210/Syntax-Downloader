#define NOMINMAX
#include "win32/win32_native_messaging.hpp"
#include "core/utf8.hpp"
#include "win32/win32_file.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>

#include <cstdint>
#include <vector>

namespace sdl::win32 {

namespace {
constexpr size_t kMaxNativeMessageBytes = 1024 * 1024;
constexpr const char* kBridgeIp = "127.0.0.1";
constexpr uint16_t kBridgePort = 36855;

bool read_exact_handle(HANDLE h, void* dst, DWORD count, std::string* err) {
    auto* ptr = static_cast<uint8_t*>(dst);
    DWORD total = 0;
    while (total < count) {
        DWORD got = 0;
        if (!ReadFile(h, ptr + total, count - total, &got, nullptr)) {
            if (err) *err = format_win32_error(GetLastError());
            return false;
        }
        if (got == 0) {
            if (err) *err = "Unexpected EOF on native messaging input";
            return false;
        }
        total += got;
    }
    return true;
}

bool write_exact_handle(HANDLE h, const void* src, DWORD count, std::string* err) {
    const auto* ptr = static_cast<const uint8_t*>(src);
    DWORD total = 0;
    while (total < count) {
        DWORD put = 0;
        if (!WriteFile(h, ptr + total, count - total, &put, nullptr)) {
            if (err) *err = format_win32_error(GetLastError());
            return false;
        }
        if (put == 0) {
            if (err) *err = "WriteFile wrote zero bytes on native messaging output";
            return false;
        }
        total += put;
    }
    return true;
}

bool probe_extension_bridge_running() {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }
    DWORD timeout_ms = 500;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(kBridgePort);
    inet_pton(AF_INET, kBridgeIp, &addr.sin_addr);

    bool ok = false;
    if (connect(sock, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == 0) {
        const char req[] = "GET /api/status HTTP/1.1\r\nHost: 127.0.0.1:36855\r\nConnection: close\r\n\r\n";
        if (send(sock, req, static_cast<int>(sizeof(req) - 1), 0) > 0) {
            char buf[512];
            int n = recv(sock, buf, sizeof(buf) - 1, 0);
            if (n > 0) {
                buf[n] = '\0';
                std::string resp(buf, static_cast<size_t>(n));
                if (resp.rfind("HTTP/1.1 200", 0) == 0 && resp.find("\"activeDownloads\"") != std::string::npos) {
                    ok = true;
                }
            }
        }
    }
    closesocket(sock);
    WSACleanup();
    return ok;
}
} // namespace

bool is_native_messaging_invocation() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return false;
    bool found = false;
    for (int i = 1; i < argc; ++i) {
        if (wcsncmp(argv[i], L"--parent-window=", 16) == 0 ||
            wcsncmp(argv[i], L"chrome-extension://", 19) == 0 ||
            wcsncmp(argv[i], L"extension://", 12) == 0) {
            found = true;
            break;
        }
    }
    LocalFree(argv);
    return found;
}

std::optional<JsonValue> read_native_message_handle(void* stdin_handle, std::string* err) {
    HANDLE h = static_cast<HANDLE>(stdin_handle);
    uint8_t len_bytes[4]{};
    if (!read_exact_handle(h, len_bytes, 4, err)) return std::nullopt;
    uint32_t len = static_cast<uint32_t>(len_bytes[0]) |
                   (static_cast<uint32_t>(len_bytes[1]) << 8) |
                   (static_cast<uint32_t>(len_bytes[2]) << 16) |
                   (static_cast<uint32_t>(len_bytes[3]) << 24);
    if (len == 0 || len > kMaxNativeMessageBytes) {
        if (err) *err = "Native message size is invalid";
        return std::nullopt;
    }
    std::string body(len, '\0');
    if (!read_exact_handle(h, body.data(), len, err)) return std::nullopt;
    return JsonValue::parse(body, err);
}

bool write_native_message_handle(void* stdout_handle, const JsonValue& payload, std::string* err) {
    HANDLE h = static_cast<HANDLE>(stdout_handle);
    std::string body = payload.dump();
    if (body.size() > kMaxNativeMessageBytes) {
        if (err) *err = "Native response exceeds size limit";
        return false;
    }
    uint32_t len = static_cast<uint32_t>(body.size());
    uint8_t len_bytes[4] = {
        static_cast<uint8_t>(len & 0xFF),
        static_cast<uint8_t>((len >> 8) & 0xFF),
        static_cast<uint8_t>((len >> 16) & 0xFF),
        static_cast<uint8_t>((len >> 24) & 0xFF)
    };
    if (!write_exact_handle(h, len_bytes, 4, err)) return false;
    if (!write_exact_handle(h, body.data(), len, err)) return false;
    if (GetFileType(h) != FILE_TYPE_PIPE) {
        FlushFileBuffers(h);
    }
    return true;
}

int run_native_messaging_host() {
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    JsonValue response = JsonValue::object();
    std::string err;
    auto msg = read_native_message_handle(hIn, &err);
    if (!msg) {
        response.set("ok", false);
        response.set("error", err.empty() ? "Invalid native message" : err);
        write_native_message_handle(hOut, response);
        return 1;
    }

    if (msg->get("command").as_string() != "launch") {
        response.set("ok", false);
        response.set("error", "Unsupported native messaging command");
        write_native_message_handle(hOut, response);
        return 1;
    }

    if (!probe_extension_bridge_running()) {
        std::wstring exe = get_exe_path();
        if (exe.empty()) {
            response.set("ok", false);
            response.set("error", "Could not locate Syntax Downloader executable");
            write_native_message_handle(hOut, response);
            return 1;
        }
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_SHOWNORMAL;
        PROCESS_INFORMATION pi{};
        std::wstring cmd = L"\"" + exe + L"\" --open-ui";
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                            DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &si, &pi)) {
            response.set("ok", false);
            response.set("error", "Could not launch Syntax Downloader: " + format_win32_error(GetLastError()));
            write_native_message_handle(hOut, response);
            return 1;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);

        bool ready = false;
        for (int i = 0; i < 100; ++i) {
            Sleep(200);
            if (probe_extension_bridge_running()) {
                ready = true;
                break;
            }
        }
        if (!ready) {
            response.set("ok", false);
            response.set("error", "Syntax Downloader started but its browser bridge did not become ready");
            write_native_message_handle(hOut, response);
            return 1;
        }
    }

    response.set("ok", true);
    write_native_message_handle(hOut, response);
    return 0;
}

} // namespace sdl::win32
