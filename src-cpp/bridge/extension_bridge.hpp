#pragma once

#include "engine/download_engine.hpp"

#include <atomic>
#include <cstdint>
#include <map>
#include <string>
#include <thread>

namespace sdl::bridge {

constexpr const char* kExtensionBridgeAddr = "127.0.0.1:36855";
constexpr const char* kExtensionOrigin = "chrome-extension://bipnlkimdcbalpjhfdohfkglafnikjla";
constexpr size_t kMaxExtensionRequestBytes = 1024 * 1024;

struct ExtensionRequest {
    std::string method;
    std::string path;
    std::string host;
    std::string origin;
    std::string content_type;
    std::string body;
};

bool valid_extension_request(const std::string& host, const std::string& origin,
                             const std::string& method, const std::string& content_type);

// Sends POST /api/focus to an already-running instance on 127.0.0.1:36855.
// Returns true if an existing instance answered 200 OK.
bool focus_existing_instance();

class ExtensionBridgeServer {
public:
    explicit ExtensionBridgeServer(engine::DownloadEngine& engine);
    ~ExtensionBridgeServer();

    bool start(uint16_t port = 36855, std::string* err = nullptr);
    void stop();
    uint16_t bound_port() const { return port_; }

private:
    engine::DownloadEngine& engine_;
    uintptr_t listen_sock_ = static_cast<uintptr_t>(~0ULL);
    uint16_t port_ = 36855;
    std::atomic<bool> running_{false};
    std::thread accept_thread_;

    void accept_loop();
    void handle_client(uintptr_t client_sock);
};

} // namespace sdl::bridge
