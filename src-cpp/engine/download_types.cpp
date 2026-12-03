#define NOMINMAX
#include "engine/download_types.hpp"
#include "core/utf8.hpp"
#include "win32/win32_file.hpp"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace sdl::engine {

JsonValue Segment::to_json() const {
    JsonValue obj = JsonValue::object();
    obj.set("index", static_cast<int64_t>(index));
    obj.set("start", start);
    obj.set("end", end);
    obj.set("downloaded", downloaded);
    return obj;
}

Segment Segment::from_json(const JsonValue& v) {
    Segment s;
    s.index = static_cast<size_t>(v.get("index").as_uint64(0));
    s.start = v.get("start").as_uint64(0);
    s.end = v.get("end").as_uint64(0);
    s.downloaded = v.get("downloaded").as_uint64(0);
    return s;
}

JsonValue Download::to_json() const {
    JsonValue obj = JsonValue::object();
    obj.set("id", id);
    obj.set("url", url);
    obj.set("filename", filename);
    obj.set("saveDir", save_dir);
    obj.set("totalSize", total_size);
    obj.set("downloadedSize", downloaded_size);
    obj.set("progress", progress);
    obj.set("speed", speed);
    obj.set("status", status);
    obj.set("stage", stage);

    JsonValue segs = JsonValue::array();
    for (const auto& s : segments) segs.push_back(s.to_json());
    obj.set("segments", std::move(segs));

    obj.set("category", category);
    obj.set("dateAdded", date_added);
    if (date_completed) obj.set("dateCompleted", *date_completed);
    else obj.set("dateCompleted", nullptr);

    if (error) obj.set("error", *error);
    else obj.set("error", nullptr);

    obj.set("resumable", resumable);
    obj.set("mimeType", mime_type);
    obj.set("isStream", is_stream);
    obj.set("maxSegments", max_segments);
    obj.set("referrer", referrer);
    obj.set("cookies", cookies);
    obj.set("userAgent", user_agent);
    if (scheduled_time) obj.set("scheduledTime", *scheduled_time);
    else obj.set("scheduledTime", nullptr);

    obj.set("nameLocked", name_locked);
    obj.set("averageSpeed", average_speed);
    obj.set("etag", etag);
    obj.set("lastModified", last_modified);
    obj.set("expectedSha256", expected_sha256);
    obj.set("hashVerified", hash_verified);
    if (!description.empty()) obj.set("description", description);
    obj.set("queueName", queue_name.empty() ? "Main Queue" : queue_name);
    if (!auth_header.empty()) obj.set("authHeader", auth_header);
    if (!media_format.empty()) obj.set("mediaFormat", media_format);
    if (embed_thumbnail) obj.set("embedThumbnail", true);
    if (write_subtitles) obj.set("writeSubtitles", true);
    return obj;
}

JsonValue Download::to_event_snapshot() const {
    JsonValue obj = JsonValue::object();
    obj.set("id", id);
    obj.set("filename", filename);
    obj.set("category", category);
    obj.set("progress", progress);
    obj.set("speed", speed);
    obj.set("downloaded", downloaded_size);
    obj.set("downloadedSize", downloaded_size);
    obj.set("total", total_size);
    obj.set("totalSize", total_size);
    obj.set("status", status);
    obj.set("stage", stage);
    JsonValue segs = JsonValue::array();
    for (const auto& s : segments) segs.push_back(s.to_json());
    obj.set("segments", std::move(segs));
    return obj;
}

Download Download::from_json(const JsonValue& v) {
    Download d;
    d.id = v.get("id").as_string();
    d.url = v.get("url").as_string();
    d.filename = v.get("filename").as_string();
    d.save_dir = v.get("saveDir").as_string();
    d.total_size = v.get("totalSize").as_uint64(0);
    d.downloaded_size = v.get("downloadedSize").as_uint64(0);
    d.progress = v.get("progress").as_double(0.0);
    d.speed = v.get("speed").as_uint64(0);
    d.status = v.get("status").as_string();
    d.stage = v.get("stage").as_string();
    for (const auto& item : v.get("segments").as_array()) {
        d.segments.push_back(Segment::from_json(item));
    }
    d.category = v.get("category").as_string();
    d.date_added = v.get("dateAdded").as_string();
    if (v.get("dateCompleted").is_string()) d.date_completed = v.get("dateCompleted").as_string();
    if (v.get("error").is_string()) d.error = v.get("error").as_string();
    d.resumable = v.get("resumable").as_bool(false);
    d.mime_type = v.get("mimeType").as_string();
    d.is_stream = v.get("isStream").as_bool(false);
    d.max_segments = v.get("maxSegments").as_uint64(8);
    if (d.max_segments == 0) d.max_segments = 8;
    d.referrer = v.get("referrer").as_string();
    d.cookies = v.get("cookies").as_string();
    d.user_agent = v.get("userAgent").as_string();
    if (v.get("scheduledTime").is_string()) d.scheduled_time = v.get("scheduledTime").as_string();
    d.name_locked = v.get("nameLocked").as_bool(false);
    d.average_speed = v.get("averageSpeed").as_uint64(0);
    d.etag = v.get("etag").as_string();
    d.last_modified = v.get("lastModified").as_string();
    d.expected_sha256 = v.get("expectedSha256").as_string();
    d.hash_verified = v.get("hashVerified").as_bool(false);
    d.description = v.get("description").as_string();
    d.queue_name = trim_ascii(v.get("queueName").as_string("Main Queue"));
    if (d.queue_name.empty()) d.queue_name = "Main Queue";
    d.auth_header = v.get("authHeader").as_string();
    d.media_format = v.get("mediaFormat").as_string();
    d.embed_thumbnail = v.get("embedThumbnail").as_bool(false);
    d.write_subtitles = v.get("writeSubtitles").as_bool(false);
    return d;
}

RateLimiter::RateLimiter() : next_slot_(std::chrono::steady_clock::now()) {}

void RateLimiter::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    next_slot_ = std::chrono::steady_clock::now();
}

bool RateLimiter::consume(uint64_t bytes, uint64_t limit_bytes_per_sec, const std::atomic<uint8_t>& control) {
    if (limit_bytes_per_sec == 0 || bytes == 0) {
        return control.load(std::memory_order_seq_cst) == kControlRunning;
    }
    std::chrono::steady_clock::time_point deadline;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto now = std::chrono::steady_clock::now();
        auto start = next_slot_ > now ? next_slot_ : now;
        auto wait_ns = static_cast<long long>((static_cast<double>(bytes) / static_cast<double>(limit_bytes_per_sec)) * 1e9);
        deadline = start + std::chrono::nanoseconds(wait_ns);
        next_slot_ = deadline;
    }
    while (true) {
        if (control.load(std::memory_order_seq_cst) != kControlRunning) {
            reset();
            return false;
        }
        auto now = std::chrono::steady_clock::now();
        if (now >= deadline) break;
        auto rem = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
        std::this_thread::sleep_for(std::min(rem, std::chrono::milliseconds(50)));
    }
    return control.load(std::memory_order_seq_cst) == kControlRunning;
}

SpeedMeter::SpeedMeter(uint64_t initial_bytes)
    : last_bytes_(initial_bytes),
      started_at_(std::chrono::steady_clock::now()),
      last_activity_(started_at_) {}

uint64_t SpeedMeter::compute_locked(std::chrono::steady_clock::time_point now) const {
    auto cutoff = now - std::chrono::milliseconds(2000);
    while (!window_.empty() && window_.front().ts < cutoff) {
        window_bytes_ = window_bytes_ >= window_.front().bytes ? (window_bytes_ - window_.front().bytes) : 0;
        window_.pop_front();
    }
    if (window_.empty() || window_bytes_ == 0) return 0;
    double idle_s = std::chrono::duration<double>(now - last_activity_).count();
    if (idle_s > 1.5) return 0;

    double span_s = std::chrono::duration<double>(now - window_.front().ts).count();
    double since_start_s = std::chrono::duration<double>(now - started_at_).count();
    double denom = std::clamp(std::max(span_s, since_start_s), 0.5, 2.0);
    return static_cast<uint64_t>(static_cast<double>(window_bytes_) / denom);
}

uint64_t SpeedMeter::sample(uint64_t total_bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto now = std::chrono::steady_clock::now();
    if (total_bytes > last_bytes_) {
        uint64_t delta = total_bytes - last_bytes_;
        window_.push_back(WindowSample{now, delta});
        window_bytes_ += delta;
        last_activity_ = now;
    }
    last_bytes_ = total_bytes;
    return compute_locked(now);
}

uint64_t SpeedMeter::current() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return compute_locked(std::chrono::steady_clock::now());
}

void SpeedMeter::reset(uint64_t total_bytes) {
    std::lock_guard<std::mutex> lock(mutex_);
    last_bytes_ = total_bytes;
    started_at_ = std::chrono::steady_clock::now();
    last_activity_ = started_at_;
    window_.clear();
    window_bytes_ = 0;
}

std::vector<Segment> allocate_segments(uint64_t total_size, size_t max_segments) {
    if (total_size == 0) {
        return {Segment{0, 0, 0, 0}};
    }
    uint64_t chunk = 1024ULL * 1024ULL;
    uint64_t useful = std::max<uint64_t>(1, (total_size + chunk - 1) / chunk);
    size_t count = static_cast<size_t>(std::min<uint64_t>(std::max<size_t>(1, max_segments), useful));
    uint64_t seg_size = (total_size + count - 1) / count;
    std::vector<Segment> out;
    out.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        uint64_t start = static_cast<uint64_t>(i) * seg_size;
        if (start >= total_size) break;
        uint64_t end = std::min<uint64_t>((static_cast<uint64_t>(i) + 1) * seg_size, total_size) - 1;
        out.push_back(Segment{i, start, end, 0});
    }
    return out;
}

bool should_reset_resume(const Download& download, const ProbeInfo& probe) {
    uint64_t segment_bytes = 0;
    for (const auto& s : download.segments) segment_bytes += s.downloaded;
    const uint64_t partial_bytes = std::max(download.downloaded_size, segment_bytes);
    const bool had_partial = partial_bytes > 0;
    if (!had_partial) return true;
    if (download.segments.empty()) return true;

    // The resume probe requested a byte range starting at the exact offset we
    // already have on disk. If the server honours it, we can safely continue
    // even when an earlier probe misreported range support.
    if (!probe.supports_ranges) return true;
    if (probe.total_size == 0 || probe.total_size < partial_bytes) return true;
    if (download.total_size != 0 && download.total_size != probe.total_size) return true;

    for (const auto& s : download.segments) {
        if (s.end < s.start) return true;
        if (s.end >= probe.total_size) return true;
        if (s.downloaded > (s.end - s.start + 1)) return true;
    }

    bool remote_changed =
        (!download.etag.empty() && !probe.etag.empty() && download.etag != probe.etag) ||
        (!download.last_modified.empty() && !probe.last_modified.empty() && download.last_modified != probe.last_modified);

    return remote_changed;
}

std::optional<ContentRange> parse_content_range(const std::string& raw) {
    std::string value = trim_ascii(raw);
    if (value.size() < 5 || !iequals_ascii(value.substr(0, 5), "bytes")) {
        return std::nullopt;
    }
    std::string rest = trim_ascii(value.substr(5));
    size_t slash = rest.find('/');
    if (slash == std::string::npos) return std::nullopt;
    std::string range_part = trim_ascii(rest.substr(0, slash));
    std::string total_part = trim_ascii(rest.substr(slash + 1));

    std::optional<uint64_t> total;
    if (total_part != "*") {
        if (total_part.empty()) return std::nullopt;
        for (unsigned char c : total_part) {
            if (!std::isdigit(c)) return std::nullopt;
        }
        char* endptr = nullptr;
        unsigned long long t = std::strtoull(total_part.c_str(), &endptr, 10);
        if (endptr != total_part.c_str() + total_part.size()) return std::nullopt;
        total = static_cast<uint64_t>(t);
    }

    if (range_part == "*") {
        return ContentRange{0, 0, total};
    }

    size_t dash = range_part.find('-');
    if (dash == std::string::npos) return std::nullopt;
    std::string start_s = trim_ascii(range_part.substr(0, dash));
    std::string end_s = trim_ascii(range_part.substr(dash + 1));
    if (start_s.empty() || end_s.empty()) return std::nullopt;
    for (unsigned char c : start_s) if (!std::isdigit(c)) return std::nullopt;
    for (unsigned char c : end_s) if (!std::isdigit(c)) return std::nullopt;

    uint64_t start = std::strtoull(start_s.c_str(), nullptr, 10);
    uint64_t end = std::strtoull(end_s.c_str(), nullptr, 10);
    if (end < start) return std::nullopt;
    return ContentRange{start, end, total};
}

std::optional<std::string> filename_from_content_disposition(const std::string& value) {
    std::optional<std::string> fallback;
    size_t pos = value.find(';');
    while (pos != std::string::npos) {
        size_t next = value.find(';', pos + 1);
        std::string param = (next == std::string::npos)
            ? value.substr(pos + 1)
            : value.substr(pos + 1, next - pos - 1);
        pos = next;

        size_t eq = param.find('=');
        if (eq == std::string::npos) continue;
        std::string name = to_lower_ascii(trim_ascii(param.substr(0, eq)));
        std::string raw = trim_ascii(param.substr(eq + 1));
        if (raw.size() >= 2 && raw.front() == '"' && raw.back() == '"') {
            raw = raw.substr(1, raw.size() - 2);
        }
        if (name == "filename*") {
            // charset'lang'encoded
            size_t q1 = raw.find('\'');
            size_t q2 = (q1 == std::string::npos) ? std::string::npos : raw.find('\'', q1 + 1);
            std::string encoded = (q2 == std::string::npos) ? raw : raw.substr(q2 + 1);
            std::string decoded = basename_utf8(percent_decode(encoded));
            if (!decoded.empty()) return decoded;
        } else if (name == "filename" && !fallback) {
            std::string unescaped;
            for (size_t i = 0; i < raw.size(); ++i) {
                if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == '"') {
                    unescaped.push_back('"');
                    ++i;
                } else {
                    unescaped.push_back(raw[i]);
                }
            }
            std::string candidate = basename_utf8(unescaped);
            if (!candidate.empty()) fallback = candidate;
        }
    }
    return fallback;
}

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
    uint64_t expected_start) {
    out = ProbeInfo{};
    if (content_type) {
        size_t semi = content_type->find(';');
        out.mime_type = trim_ascii(semi == std::string::npos ? *content_type : content_type->substr(0, semi));
    }
    if (content_disposition) {
        out.filename = filename_from_content_disposition(*content_disposition);
    }
    out.etag = etag.value_or("");
    out.last_modified = last_modified.value_or("");

    if (status_code == 416) {
        if (content_range) {
            if (auto cr = parse_content_range(*content_range); cr && cr->total) {
                out.total_size = *cr->total;
                // 416 on an offset probe means the offset is at (or past) the
                // end of the file, so the range mechanism is clearly working.
                out.supports_ranges = expected_start > 0;
            }
        }
        return true;
    }
    if (status_code == 206) {
        if (content_range) {
            if (auto cr = parse_content_range(*content_range); cr && cr->total && *cr->total > 0) {
                out.total_size = *cr->total;
                out.supports_ranges = (cr->start == expected_start && cr->end < *cr->total);
                return true;
            }
        }
        // A 206 without a usable Content-Range cannot be trusted for offsets.
        out.supports_ranges = false;
        out.total_size = 0;
        return true;
    }
    if (status_code < 200 || status_code >= 300) {
        err = "Server returned HTTP " + std::to_string(status_code);
        return false;
    }
    if (content_length) {
        char* endptr = nullptr;
        unsigned long long v = std::strtoull(content_length->c_str(), &endptr, 10);
        if (endptr != content_length->c_str()) {
            out.total_size = static_cast<uint64_t>(v);
        }
    }
    return true;
}

int retry_delay_ms(size_t attempt) {
    size_t shift = std::min<size_t>(attempt, 3);
    return 500 * (1 << shift);
}

std::optional<int> retry_after_delay_ms(const std::optional<std::string>& value) {
    if (!value) return std::nullopt;
    std::string s = trim_ascii(*value);
    if (s.empty()) return std::nullopt;
    bool all_digits = std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
    if (all_digits) {
        unsigned long long secs = std::strtoull(s.c_str(), nullptr, 10);
        int ms = static_cast<int>(std::min<unsigned long long>(secs * 1000ULL, kMaxRetryDelayMs));
        return ms;
    }
    return std::nullopt;
}

bool retryable_http_status(int status_code) {
    return status_code >= 500 || status_code == 429 || status_code == 408 || status_code == 425;
}

bool wait_with_delay(const std::atomic<uint8_t>& control, int delay_ms) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms);
    while (control.load(std::memory_order_seq_cst) == kControlRunning) {
        auto now = std::chrono::steady_clock::now();
        if (now >= deadline) return true;
        auto rem = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
        std::this_thread::sleep_for(std::min(rem, std::chrono::milliseconds(100)));
    }
    return false;
}

std::string category_for(const std::string& filename) {
    size_t dot = filename.rfind('.');
    if (dot == std::string::npos) return "Other";
    std::string ext = to_lower_ascii(filename.substr(dot + 1));
    if (ext == "mp4" || ext == "mkv" || ext == "avi" || ext == "mov" || ext == "wmv" ||
        ext == "flv" || ext == "webm" || ext == "m4v" || ext == "mpg" || ext == "mpeg" || ext == "3gp" || ext == "ts") {
        return "Videos";
    }
    if (ext == "mp3" || ext == "flac" || ext == "wav" || ext == "aac" || ext == "ogg" || ext == "wma" || ext == "m4a") {
        return "Music";
    }
    if (ext == "pdf" || ext == "doc" || ext == "docx" || ext == "xls" || ext == "xlsx" ||
        ext == "ppt" || ext == "pptx" || ext == "txt" || ext == "rtf" || ext == "odt" || ext == "csv" || ext == "epub") {
        return "Documents";
    }
    if (ext == "zip" || ext == "rar" || ext == "7z" || ext == "tar" || ext == "gz" ||
        ext == "bz2" || ext == "xz" || ext == "iso" || ext == "tgz" || ext == "cab") {
        return "Compressed";
    }
    if (ext == "exe" || ext == "msi" || ext == "deb" || ext == "rpm" || ext == "apk" || ext == "dmg") {
        return "Programs";
    }
    if (ext == "jpg" || ext == "jpeg" || ext == "png" || ext == "gif" || ext == "bmp" ||
        ext == "svg" || ext == "webp" || ext == "ico") {
        return "Images";
    }
    return "Other";
}

std::optional<std::string> category_subfolder(const JsonValue& settings, const std::string& category) {
    const auto& cats = settings.get("categories").as_object();
    for (const auto& [k, entry] : cats) {
        if (entry.get("name").as_string() == category) {
            std::string dir = trim_ascii(entry.get("dir").as_string());
            if (!dir.empty()) return dir;
        }
    }
    return std::nullopt;
}

JsonValue default_settings() {
    auto make_cat = [](const std::string& name, std::initializer_list<const char*> exts,
                       const std::string& icon, const std::string& dir) {
        JsonValue c = JsonValue::object();
        c.set("name", name);
        JsonValue arr = JsonValue::array();
        for (const char* e : exts) arr.push_back(std::string(e));
        c.set("extensions", std::move(arr));
        c.set("icon", icon);
        c.set("dir", dir);
        return c;
    };

    JsonValue cats = JsonValue::object();
    cats.set("compressed", make_cat("Compressed", {".zip",".rar",".7z",".tar",".gz",".bz2",".xz",".iso"}, "archive", "Compressed"));
    cats.set("documents", make_cat("Documents", {".pdf",".doc",".docx",".xls",".xlsx",".ppt",".pptx",".txt",".rtf",".odt",".csv"}, "file-text", "Documents"));
    cats.set("music", make_cat("Music", {".mp3",".flac",".wav",".aac",".ogg",".wma",".m4a"}, "music", "Music"));
    cats.set("video", make_cat("Videos", {".mp4",".mkv",".avi",".mov",".wmv",".flv",".webm",".m4v"}, "video", "Videos"));
    cats.set("programs", make_cat("Programs", {".exe",".msi",".deb",".rpm",".apk"}, "package", "Programs"));
    cats.set("images", make_cat("Images", {".jpg",".jpeg",".png",".gif",".bmp",".svg",".webp",".ico"}, "image", "Images"));
    cats.set("other", make_cat("Other", {}, "file", "Other"));

    JsonValue s = JsonValue::object();
    s.set("downloadDir", wide_to_utf8(win32::get_default_downloads_dir()));
    s.set("maxConcurrent", 3);
    s.set("maxSegments", 8);
    s.set("speedLimit", 0);
    s.set("clipboardMonitoring", true);
    s.set("organizeByCategory", true);
    s.set("theme", "light");
    s.set("startMinimized", false);
    s.set("startWithWindows", false);
    s.set("closeToTray", true);
    s.set("notifications", true);
    s.set("shutdownAfterComplete", false);
    s.set("updateFeedUrl", "https://gist.githubusercontent.com/Harry2210/d461b829673780c2340d6e54b85d51a9/raw/Syntax%2520downloader%2520version.json");
    s.set("autoCheckUpdates", true);
    s.set("bandwidthSchedule", JsonValue::array());
    s.set("categories", std::move(cats));

    auto make_q = [](const std::string& name, int conc, const std::string& start_t, const std::string& end_t, const std::string& post) {
        JsonValue q = JsonValue::object();
        q.set("name", name);
        q.set("maxConcurrent", conc);
        q.set("startTime", start_t);
        q.set("endTime", end_t);
        q.set("postAction", post);
        return q;
    };
    JsonValue qs = JsonValue::array();
    qs.push_back(make_q("Main Queue", 3, "", "", "none"));
    qs.push_back(make_q("Night Queue", 2, "00:00", "07:00", "none"));
    qs.push_back(make_q("Audio Queue", 4, "", "", "none"));
    s.set("queues", std::move(qs));

    s.set("proxyType", "none");
    s.set("proxyHost", "");
    s.set("proxyPort", 0);
    s.set("proxyUser", "");
    s.set("proxyPass", "");
    s.set("customUserAgent", "");
    s.set("autoVirusScan", false);
    s.set("postDownloadCommand", "");
    s.set("duplicateAction", "ask");
    s.set("showProgressWindow", false);
    s.set("showDropBasket", false);
    return s;
}

static std::optional<int> parse_hhmm_minutes(const std::string& raw) {
    std::string s = trim_ascii(raw);
    int hh = 0, mm = 0;
    if (std::sscanf(s.c_str(), "%d:%d", &hh, &mm) != 2) return std::nullopt;
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return std::nullopt;
    return hh * 60 + mm;
}

uint64_t effective_speed_limit(const JsonValue& settings) {
    const auto& sched = settings.get("bandwidthSchedule");
    if (sched.is_array() && !sched.as_array().empty()) {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        int weekday = st.wDayOfWeek; // 0 = Sunday
        int now_min = st.wHour * 60 + st.wMinute;

        for (const auto& entry : sched.as_array()) {
            const auto& days = entry.get("days");
            bool day_ok = true;
            if (days.is_array()) {
                day_ok = false;
                for (const auto& d : days.as_array()) {
                    if (d.is_int() && d.as_int(-1) == weekday) {
                        day_ok = true;
                        break;
                    }
                    if (d.is_string() && std::atoi(d.as_string().c_str()) == weekday) {
                        day_ok = true;
                        break;
                    }
                }
            }
            if (!day_ok) continue;

            auto start = parse_hhmm_minutes(entry.get("start").as_string());
            auto end = parse_hhmm_minutes(entry.get("end").as_string());
            if (!start || !end) continue;

            bool in_window = (*start <= *end)
                ? (now_min >= *start && now_min < *end)
                : (now_min >= *start || now_min < *end);
            if (!in_window) continue;

            if (entry.get("unlimited").as_bool(false)) return 0;
            if (entry.contains("limit") && entry.get("limit").is_number()) {
                return entry.get("limit").as_uint64(0);
            }
            if (entry.contains("limitKbps") && entry.get("limitKbps").is_number()) {
                return entry.get("limitKbps").as_uint64(0) * 1024ULL;
            }
        }
    }
    return settings.get("speedLimit").as_uint64(0);
}

static std::vector<uint64_t> parse_version_parts(const std::string& v) {
    std::string s = trim_ascii(v);
    if (!s.empty() && (s[0] == 'v' || s[0] == 'V')) s = s.substr(1);
    std::vector<uint64_t> parts;
    size_t start = 0;
    while (start <= s.size()) {
        size_t dot = s.find('.', start);
        std::string seg = (dot == std::string::npos) ? s.substr(start) : s.substr(start, dot - start);
        size_t cut = seg.find_first_of("-+");
        if (cut != std::string::npos) seg.resize(cut);
        if (!seg.empty() && std::isdigit(static_cast<unsigned char>(seg[0]))) {
            parts.push_back(std::strtoull(seg.c_str(), nullptr, 10));
        }
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return parts;
}

bool is_version_newer(const std::string& remote, const std::string& current) {
    auto r = parse_version_parts(remote);
    auto c = parse_version_parts(current);
    size_t n = std::max(r.size(), c.size());
    for (size_t i = 0; i < n; ++i) {
        uint64_t rv = i < r.size() ? r[i] : 0;
        uint64_t cv = i < c.size() ? c[i] : 0;
        if (rv > cv) return true;
        if (rv < cv) return false;
    }
    return false;
}

} // namespace sdl::engine
