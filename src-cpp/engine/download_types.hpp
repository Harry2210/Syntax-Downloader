#pragma once

#include "core/json.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace sdl::engine {

constexpr uint8_t kControlRunning = 0;
constexpr uint8_t kControlPause = 1;
constexpr uint8_t kControlCancel = 2;

constexpr size_t kMaxSegmentAttempts = 5;
constexpr size_t kMaxProbeAttempts = 3;
constexpr int kMaxRetryDelayMs = 30000;
constexpr int kDownloadConnectTimeoutMs = 8000;
constexpr int kDownloadReadTimeoutMs = 20000;
constexpr int kProgressEventIntervalMs = 250;
constexpr int kProgressPersistIntervalMs = 500;
constexpr const char* kAppVersion = "2.0.1";

struct Segment {
    size_t index = 0;
    uint64_t start = 0;
    uint64_t end = 0;
    uint64_t downloaded = 0;

    JsonValue to_json() const;
    static Segment from_json(const JsonValue& v);
};

struct Download {
    std::string id;
    std::string url;
    std::string filename;
    std::string save_dir;
    uint64_t total_size = 0;
    uint64_t downloaded_size = 0;
    double progress = 0.0;
    uint64_t speed = 0;
    std::string status;
    std::string stage;
    std::vector<Segment> segments;
    std::string category;
    std::string date_added;
    std::optional<std::string> date_completed;
    std::optional<std::string> error;
    bool resumable = false;
    std::string mime_type;
    bool is_stream = false;
    uint64_t max_segments = 8;
    std::string referrer;
    std::string cookies;
    std::string user_agent;
    std::optional<std::string> scheduled_time;
    bool name_locked = false;
    uint64_t average_speed = 0;
    std::string etag;
    std::string last_modified;
    std::string expected_sha256;
    bool hash_verified = false;
    std::string description;
    std::string queue_name = "Main Queue";
    std::string auth_header;
    std::string media_format;
    bool embed_thumbnail = false;
    bool write_subtitles = false;

    JsonValue to_json() const;
    JsonValue to_event_snapshot() const;
    static Download from_json(const JsonValue& v);
};

struct ProbeInfo {
    bool supports_ranges = false;
    uint64_t total_size = 0;
    std::string mime_type;
    std::optional<std::string> filename;
    std::string etag;
    std::string last_modified;
};

struct ContentRange {
    uint64_t start = 0;
    uint64_t end = 0;
    std::optional<uint64_t> total;
};

class RateLimiter {
public:
    RateLimiter();
    void reset();
    bool consume(uint64_t bytes, uint64_t limit_bytes_per_sec, const std::atomic<uint8_t>& control);

private:
    std::mutex mutex_;
    std::chrono::steady_clock::time_point next_slot_;
};

class SpeedMeter {
public:
    explicit SpeedMeter(uint64_t initial_bytes);
    uint64_t sample(uint64_t total_bytes);
    uint64_t current() const;
    void reset(uint64_t total_bytes);

private:
    struct WindowSample {
        std::chrono::steady_clock::time_point ts;
        uint64_t bytes = 0;
    };

    uint64_t compute_locked(std::chrono::steady_clock::time_point now) const;

    mutable std::mutex mutex_;
    uint64_t last_bytes_ = 0;
    std::chrono::steady_clock::time_point started_at_;
    std::chrono::steady_clock::time_point last_activity_;
    mutable std::deque<WindowSample> window_;
    mutable uint64_t window_bytes_ = 0;
};

std::vector<Segment> allocate_segments(uint64_t total_size, size_t max_segments);
bool should_reset_resume(const Download& download, const ProbeInfo& probe);

std::optional<ContentRange> parse_content_range(const std::string& value);
std::optional<std::string> filename_from_content_disposition(const std::string& value);
bool probe_download_metadata(
    int status_code,
    const std::optional<std::string>& content_range,
    const std::optional<std::string>& content_length,
    const std::optional<std::string>& content_disposition,
    const std::optional<std::string>& content_type,
    const std::optional<std::string>& etag,
    const std::optional<std::string>& last_modified,
    ProbeInfo& out,
    std::string& err,
    uint64_t expected_start = 0);

int retry_delay_ms(size_t attempt);
std::optional<int> retry_after_delay_ms(const std::optional<std::string>& value);
bool retryable_http_status(int status_code);
bool wait_with_delay(const std::atomic<uint8_t>& control, int delay_ms);

std::string category_for(const std::string& filename);
std::optional<std::string> category_subfolder(const JsonValue& settings, const std::string& category);
JsonValue default_settings();

uint64_t effective_speed_limit(const JsonValue& settings);
bool is_version_newer(const std::string& remote, const std::string& current);

} // namespace sdl::engine
