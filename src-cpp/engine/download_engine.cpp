#define NOMINMAX
#include "engine/download_engine.hpp"
#include "core/utf8.hpp"
#include "engine/http_socket.hpp"
#include "engine/media_downloader.hpp"
#include "engine/sha256.hpp"
#include "engine/url_tools.hpp"
#include "win32/win32_file.hpp"
#include "win32/win32_registry.hpp"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

namespace sdl::engine {

namespace {

JsonValue load_json_recover(const std::wstring& path) {
    std::string raw;
    if (!win32::read_all_bytes(path, raw)) {
        return JsonValue();
    }
    // Editors such as PowerShell's Set-Content may prepend a UTF-8 BOM; the
    // JSON parser would reject the file and the engine would then persist an
    // empty list, silently losing every saved download.
    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB &&
        static_cast<unsigned char>(raw[2]) == 0xBF) {
        raw.erase(0, 3);
    }
    auto parsed = JsonValue::parse(raw);
    if (parsed) return *parsed;

    // Backup corrupt file with timestamp
    SYSTEMTIME st{};
    GetSystemTime(&st);
    wchar_t suffix[48];
    std::swprintf(suffix, 48, L".corrupt-%04u%02u%02u%02u%02u%02u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    win32::move_file_replace(path, path + suffix);
    return JsonValue();
}

void apply_download_headers(HttpRequest& req, const Download& d) {
    req.headers.emplace_back("Accept-Encoding", "identity");
    if (!d.referrer.empty()) req.headers.emplace_back("Referer", d.referrer);
    if (!d.user_agent.empty()) req.headers.emplace_back("User-Agent", d.user_agent);
    if (!d.cookies.empty()) req.headers.emplace_back("Cookie", d.cookies);
    if (!d.auth_header.empty()) req.headers.emplace_back("Authorization", d.auth_header);
}

bool probe_remote(const Download& d, const std::atomic<uint8_t>& control, ProbeInfo& out,
                  bool& cancelled, std::string& err_out, uint64_t range_start = 0) {
    cancelled = false;
    std::string last_err = "the server kept returning a temporary error";
    const std::string range_value = range_start > 0
        ? ("bytes=" + std::to_string(range_start) + "-" + std::to_string(range_start))
        : std::string("bytes=0-0");

    for (size_t attempt = 0; attempt < kMaxProbeAttempts; ++attempt) {
        if (control.load(std::memory_order_seq_cst) != kControlRunning) {
            cancelled = true;
            return false;
        }
        HttpRequest req;
        req.method = "GET";
        req.url = d.url;
        req.connect_timeout_ms = kDownloadConnectTimeoutMs;
        req.read_timeout_ms = kDownloadReadTimeoutMs;
        apply_download_headers(req, d);
        req.headers.emplace_back("Range", range_value);

        HttpResponse captured_resp;
        bool has_headers = false;
        HttpResult res = http_execute(
            req, &control,
            [&](const HttpResponse& r, std::string&) {
                captured_resp = r;
                has_headers = true;
                return false; // Probe only needs status & headers
            },
            nullptr, nullptr);

        if (res.cancelled) {
            cancelled = true;
            return false;
        }
        if (has_headers) {
            auto retry_after = retry_after_delay_ms(captured_resp.header("retry-after"));
            if (retryable_http_status(captured_resp.status_code) && attempt + 1 < kMaxProbeAttempts) {
                if (!wait_with_delay(control, retry_after.value_or(retry_delay_ms(attempt)))) {
                    cancelled = true;
                    return false;
                }
                continue;
            }
            std::string meta_err;
            if (!probe_download_metadata(
                    captured_resp.status_code,
                    captured_resp.header("content-range"),
                    captured_resp.header("content-length"),
                    captured_resp.header("content-disposition"),
                    captured_resp.header("content-type"),
                    captured_resp.header("etag"),
                    captured_resp.header("last-modified"),
                    out, meta_err, range_start)) {
                err_out = meta_err;
                return false;
            }
            return true;
        }
        last_err = res.error.empty() ? last_err : res.error;
        if ((res.is_timeout || res.is_connect_error) && attempt + 1 < kMaxProbeAttempts) {
            if (!wait_with_delay(control, retry_delay_ms(attempt))) {
                cancelled = true;
                return false;
            }
            continue;
        }
        break;
    }

    err_out = "Could not probe download URL: " + last_err;
    return false;
}

std::string normalize_update_feed_url(const std::string& configured) {
    std::string clean = trim_ascii(configured);
    while (!clean.empty() && (clean.back() == ',' || clean.back() == ';' || clean.back() == ' ')) {
        clean.pop_back();
    }
    if (clean.find("gist.githubusercontent.com") != std::string::npos) {
        size_t raw_idx = clean.find("/raw/");
        if (raw_idx != std::string::npos) {
            std::string after_raw = clean.substr(raw_idx + 5);
            size_t slash_idx = after_raw.find('/');
            if (slash_idx == 40) {
                std::string seg = after_raw.substr(0, slash_idx);
                bool hex40 = std::all_of(seg.begin(), seg.end(), [](unsigned char c) {
                    return std::isxdigit(c) != 0;
                });
                if (hex40) {
                    clean = clean.substr(0, raw_idx) + "/raw/" + after_raw.substr(slash_idx + 1);
                }
            }
        }
    }
    std::string encoded;
    encoded.reserve(clean.size() + 16);
    for (char c : clean) {
        if (c == ' ') encoded += "%20";
        else encoded.push_back(c);
    }
    clean = std::move(encoded);
    if (clean.find("gist.githubusercontent.com") != std::string::npos &&
        clean.find("Syntax%20downloader") != std::string::npos &&
        clean.find("Syntax%2520downloader") == std::string::npos) {
        size_t pos = clean.find("Syntax%20downloader");
        clean.replace(pos, 19, "Syntax%2520downloader");
    }
    return clean;
}

bool run_hidden_process(const std::wstring& exe_and_args) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring cmd = exe_and_args;
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }
    return false;
}

void apply_proxy_and_ua_from_settings(const JsonValue& settings) {
    ProxyConfig p;
    std::string pt = to_lower_ascii(trim_ascii(settings.get("proxyType").as_string("none")));
    if (pt == "http") p.type = ProxyType::Http;
    else if (pt == "socks5") p.type = ProxyType::Socks5;
    else p.type = ProxyType::None;
    p.host = trim_ascii(settings.get("proxyHost").as_string());
    int port = static_cast<int>(settings.get("proxyPort").as_int(0));
    p.port = (port > 0 && port <= 65535) ? static_cast<uint16_t>(port) : 0;
    p.username = settings.get("proxyUser").as_string();
    p.password = settings.get("proxyPass").as_string();
    set_global_proxy(p);
    set_global_user_agent(settings.get("customUserAgent").as_string());
}

std::string replace_all_str(std::string s, const std::string& from, const std::string& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

void run_post_download_hooks(const JsonValue& settings, const Download& d) {
    std::wstring full_file = win32::join_path(utf8_to_wide(d.save_dir), utf8_to_wide(d.filename));
    if (settings.get("autoVirusScan").as_bool(false) && win32::file_exists(full_file)) {
        wchar_t pf[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) > 0) {
            std::wstring mp = win32::join_path(pf, L"Windows Defender\\MpCmdRun.exe");
            if (win32::file_exists(mp)) {
                run_hidden_process(L"\"" + mp + L"\" -Scan -ScanType 3 -File \"" + full_file + L"\"");
            }
        }
    }
    std::string custom_cmd = trim_ascii(settings.get("postDownloadCommand").as_string());
    if (!custom_cmd.empty()) {
        std::string expanded = replace_all_str(custom_cmd, "{file}", wide_to_utf8(full_file));
        expanded = replace_all_str(expanded, "{dir}", d.save_dir);
        expanded = replace_all_str(expanded, "{url}", d.url);
        run_hidden_process(L"cmd.exe /C " + utf8_to_wide(expanded));
    }
}

bool is_queue_window_active_now(const QueueConfig& q) {
    int sh = 0, sm = 0, eh = 0, em = 0;
    if (std::sscanf(q.start_time.c_str(), "%d:%d", &sh, &sm) != 2) return false;
    if (std::sscanf(q.end_time.c_str(), "%d:%d", &eh, &em) != 2) return false;
    if (sh < 0 || sh > 23 || sm < 0 || sm > 59 || eh < 0 || eh > 23 || em < 0 || em > 59) return false;
    SYSTEMTIME st{};
    GetLocalTime(&st);
    int now_m = st.wHour * 60 + st.wMinute;
    int s_m = sh * 60 + sm;
    int e_m = eh * 60 + em;
    return (s_m <= e_m) ? (now_m >= s_m && now_m < e_m) : (now_m >= s_m || now_m < e_m);
}

} // namespace

DownloadEngine::DownloadEngine(std::wstring data_dir) : data_dir_(std::move(data_dir)) {
    ensure_winsock_initialized();
    win32::create_directories(data_dir_);

    JsonValue loaded_settings = load_json_recover(win32::join_path(data_dir_, L"settings.json"));
    if (loaded_settings.is_object()) {
        settings_ = default_settings();
        for (const auto& [k, v] : loaded_settings.as_object()) {
            settings_.set(k, v);
        }
    } else {
        settings_ = default_settings();
    }

    JsonValue loaded_downloads = load_json_recover(win32::join_path(data_dir_, L"downloads.json"));
    // Accept a single object as a one-element list so a hand-edited file (or a
    // serializer that unwraps single-element arrays) cannot wipe the list.
    std::vector<JsonValue> download_items;
    if (loaded_downloads.is_array()) {
        download_items = loaded_downloads.as_array();
    } else if (loaded_downloads.is_object()) {
        download_items.push_back(loaded_downloads);
    }
    for (const auto& item : download_items) {
        Download d = Download::from_json(item);
        if (d.id.empty() || d.url.empty()) continue;
        if (d.status == "downloading") {
            d.status = "paused";
            d.stage = "Paused";
            d.speed = 0;
        }
        d.average_speed = std::max(d.average_speed, d.speed);
        downloads_.push_back(std::move(d));
    }

    speed_limit_.store(effective_speed_limit(settings_), std::memory_order_seq_cst);
    apply_proxy_and_ua_from_settings(settings_);
    persist_all();
}

DownloadEngine::~DownloadEngine() {
    stop_all_services();
}

void DownloadEngine::set_callbacks(EngineCallbacks callbacks) {
    std::lock_guard<std::mutex> lock(cb_mutex_);
    callbacks_ = std::move(callbacks);
}

EngineCallbacks DownloadEngine::copy_callbacks() {
    std::lock_guard<std::mutex> lock(cb_mutex_);
    return callbacks_;
}

void DownloadEngine::track_helper(std::thread t) {
    std::lock_guard<std::mutex> lock(helpers_mutex_);
    detached_helpers_.push_back(std::move(t));
}

void DownloadEngine::start_background_services() {
    bool autostart = settings_.get("startWithWindows").as_bool(false);
    win32::set_autostart_registry(autostart, win32::get_exe_path());

    refresh_speed_limit();
    restore_scheduled_downloads();
    start_next_queued();

    bandwidth_thread_ = std::thread([this]() {
        while (!stopping_.load(std::memory_order_seq_cst)) {
            for (int i = 0; i < 300 && !stopping_.load(std::memory_order_seq_cst); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            if (stopping_.load(std::memory_order_seq_cst)) break;
            uint64_t prev = speed_limit_.load(std::memory_order_seq_cst);
            refresh_speed_limit();
            uint64_t cur = speed_limit_.load(std::memory_order_seq_cst);
            if (cur != prev) {
                notify_speed();
            }
            for (const auto& q : get_queues()) {
                if (!q.start_time.empty() && !q.end_time.empty() && is_queue_window_active_now(q)) {
                    start_queue(q.name);
                }
            }
        }
    });
}

void DownloadEngine::stop_all_services() {
    if (stopping_.exchange(true, std::memory_order_seq_cst)) return;

    // Signal all active downloads to pause cleanly so partial state is preserved on exit
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        schedule_tokens_.clear();
        for (auto& [id, ctrl] : controls_) {
            if (ctrl->load(std::memory_order_seq_cst) == kControlRunning) {
                ctrl->store(kControlPause, std::memory_order_seq_cst);
            }
        }
    }

    std::vector<std::thread> to_join;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (auto& [id, t] : tasks_) {
            if (t.joinable()) to_join.push_back(std::move(t));
        }
        tasks_.clear();
    }
    for (auto& t : to_join) {
        if (t.joinable()) t.join();
    }

    if (bandwidth_thread_.joinable()) {
        bandwidth_thread_.join();
    }

    std::vector<std::thread> helpers;
    {
        std::lock_guard<std::mutex> lock(helpers_mutex_);
        helpers = std::move(detached_helpers_);
        detached_helpers_.clear();
    }
    for (auto& t : helpers) {
        if (t.joinable()) t.join();
    }
    persist_all();
}

bool DownloadEngine::persist_all() {
    std::lock_guard<std::mutex> p_lock(persist_mutex_);
    std::string settings_bytes;
    std::string downloads_bytes;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        settings_bytes = settings_.dump(2);
        JsonValue arr = JsonValue::array();
        for (const auto& d : downloads_) arr.push_back(d.to_json());
        downloads_bytes = arr.dump(2);
    }
    std::string err;
    bool ok1 = win32::write_bytes_atomic(win32::join_path(data_dir_, L"settings.json"),
                                         settings_bytes.data(), settings_bytes.size(), &err);
    bool ok2 = win32::write_bytes_atomic(win32::join_path(data_dir_, L"downloads.json"),
                                         downloads_bytes.data(), downloads_bytes.size(), &err);
    return ok1 && ok2;
}

bool DownloadEngine::persist_downloads() {
    std::lock_guard<std::mutex> p_lock(persist_mutex_);
    std::string downloads_bytes;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        JsonValue arr = JsonValue::array();
        for (const auto& d : downloads_) arr.push_back(d.to_json());
        downloads_bytes = arr.dump(2);
    }
    return win32::write_bytes_atomic(win32::join_path(data_dir_, L"downloads.json"),
                                     downloads_bytes.data(), downloads_bytes.size());
}

JsonValue DownloadEngine::get_settings() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return settings_;
}

JsonValue DownloadEngine::update_settings(const JsonValue& updates, std::string* err) {
    JsonValue result;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (updates.is_object()) {
            for (const auto& [k, v] : updates.as_object()) {
                settings_.set(k, v);
            }
        }
        result = settings_;
    }
    if (!persist_all() && err) {
        *err = "Failed to save settings";
    }
    if (!result.get("shutdownAfterComplete").as_bool(false)) {
        cancel_pending_shutdown();
    }
    apply_proxy_and_ua_from_settings(result);
    refresh_speed_limit();
    bool autostart = result.get("startWithWindows").as_bool(false);
    win32::set_autostart_registry(autostart, win32::get_exe_path());
    start_next_queued();
    return result;
}

std::vector<Download> DownloadEngine::get_downloads() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return downloads_;
}

std::optional<Download> DownloadEngine::get_download(const std::string& id) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    for (const auto& d : downloads_) {
        if (d.id == id) return d;
    }
    return std::nullopt;
}

std::optional<Download> DownloadEngine::mutate_download(const std::string& id,
                                                        const std::function<void(Download&)>& fn,
                                                        bool persist_now) {
    std::optional<Download> snap;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (auto& d : downloads_) {
            if (d.id == id) {
                fn(d);
                snap = d;
                break;
            }
        }
    }
    if (snap && persist_now) {
        persist_downloads();
    }
    return snap;
}

void DownloadEngine::register_speed_meter(const std::string& id, std::shared_ptr<SpeedMeter> meter) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (meter) speed_meters_[id] = std::move(meter);
    else speed_meters_.erase(id);
}

void DownloadEngine::unregister_speed_meter(const std::string& id) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    speed_meters_.erase(id);
}

void DownloadEngine::notify_progress(const Download& d) {
    auto cb = copy_callbacks();
    if (cb.on_progress) cb.on_progress(d);
}

void DownloadEngine::notify_speed() {
    auto cb = copy_callbacks();
    if (cb.on_speed) {
        cb.on_speed(active_download_speed(), active_download_count(), current_speed_limit());
    }
}

void DownloadEngine::request_focus() {
    auto cb = copy_callbacks();
    if (cb.on_focus_requested) cb.on_focus_requested();
}

void DownloadEngine::stop_task(const std::string& id, uint8_t signal) {
    std::thread t;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto cit = controls_.find(id);
        if (cit != controls_.end() && cit->second) {
            cit->second->store(signal, std::memory_order_seq_cst);
        }
        auto tit = tasks_.find(id);
        if (tit != tasks_.end()) {
            t = std::move(tit->second);
            tasks_.erase(tit);
        }
    }
    if (t.joinable()) {
        t.join();
    }
}

void DownloadEngine::clear_schedule(const std::string& id) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    schedule_tokens_.erase(id);
}

void DownloadEngine::refresh_speed_limit() {
    uint64_t lim = 0;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        lim = effective_speed_limit(settings_);
    }
    speed_limit_.store(lim, std::memory_order_seq_cst);
    if (lim == 0) rate_limiter_.reset();
}

uint64_t DownloadEngine::current_speed_limit() {
    return speed_limit_.load(std::memory_order_seq_cst);
}

size_t DownloadEngine::active_download_count() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    size_t count = 0;
    for (const auto& d : downloads_) {
        if (d.status == "downloading") ++count;
    }
    return count;
}

uint64_t DownloadEngine::active_download_speed() {
    std::vector<std::shared_ptr<SpeedMeter>> active_meters;
    uint64_t fallback_sum = 0;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            if (d.status != "downloading") continue;
            auto it = speed_meters_.find(d.id);
            if (it != speed_meters_.end() && it->second) {
                active_meters.push_back(it->second);
            } else {
                fallback_sum += d.speed;
            }
        }
    }
    uint64_t sum = fallback_sum;
    for (const auto& m : active_meters) {
        sum += m->current();
    }
    return sum;
}

std::vector<Download> DownloadEngine::sync_active_speeds() {
    std::vector<std::pair<std::string, std::shared_ptr<SpeedMeter>>> active;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            if (d.status == "downloading") {
                auto it = speed_meters_.find(d.id);
                active.emplace_back(d.id, it != speed_meters_.end() ? it->second : nullptr);
            }
        }
    }
    std::vector<Download> changed;
    if (active.empty()) return changed;

    std::vector<std::pair<std::string, uint64_t>> live;
    live.reserve(active.size());
    for (const auto& kv : active) {
        live.emplace_back(kv.first, kv.second ? kv.second->current() : 0);
    }

    std::lock_guard<std::mutex> lock(state_mutex_);
    for (const auto& kv : live) {
        for (auto& d : downloads_) {
            if (d.id == kv.first && d.status == "downloading") {
                if (d.speed != kv.second) {
                    d.speed = kv.second;
                    changed.push_back(d);
                }
                break;
            }
        }
    }
    return changed;
}

void DownloadEngine::cancel_pending_shutdown() {
    std::lock_guard<std::mutex> lock(shutdown_mutex_);
    if (shutdown_triggered_.exchange(0, std::memory_order_seq_cst) == 0) return;
    run_hidden_process(L"shutdown.exe /a");
}

void DownloadEngine::maybe_shutdown_after_complete() {
    std::lock_guard<std::mutex> lock(shutdown_mutex_);
    bool enabled = false;
    bool all_finished = false;
    {
        std::lock_guard<std::mutex> slock(state_mutex_);
        enabled = settings_.get("shutdownAfterComplete").as_bool(false);
        if (enabled && !downloads_.empty()) {
            all_finished = std::all_of(downloads_.begin(), downloads_.end(), [](const Download& d) {
                return d.status == "complete" || d.status == "cancelled";
            });
        }
    }
    if (!enabled || !all_finished) return;
    if (shutdown_triggered_.exchange(1, std::memory_order_seq_cst) != 0) return;
    run_hidden_process(L"shutdown.exe /s /t 60 /c \"Syntax Downloader finished its queue.\"");
}

std::optional<Download> DownloadEngine::add_download(
    const std::string& url,
    const std::optional<std::string>& filename,
    const std::optional<std::string>& save_dir,
    const JsonValue& options,
    std::string& err_out) {
    auto parsed = parse_url(url);
    if (!parsed) {
        err_out = "Invalid URL: only HTTP and HTTPS downloads are supported";
        return std::nullopt;
    }

    bool stream = requires_media_extractor(*parsed, options.get("isStream").as_bool(false));
    bool name_locked = filename.has_value() && !trim_ascii(*filename).empty();
    std::string raw_name = name_locked ? *filename : url_filename_from_url(url);
    std::string clean_name = sanitize_filename(raw_name);

    JsonValue cur_settings = get_settings();
    std::string derived_cat = category_for(clean_name);
    std::string category = (derived_cat == "Other" && stream) ? "Videos" : derived_cat;

    std::wstring resolved_dir;
    if (save_dir && !trim_ascii(*save_dir).empty()) {
        resolved_dir = utf8_to_wide(trim_ascii(*save_dir));
    } else {
        std::string cfg = cur_settings.get("downloadDir").as_string();
        resolved_dir = cfg.empty() ? win32::get_default_downloads_dir() : utf8_to_wide(cfg);
    }

    if (cur_settings.get("organizeByCategory").as_bool(true)) {
        if (auto subfolder = category_subfolder(cur_settings, category)) {
            std::wstring sub_w = utf8_to_wide(*subfolder);
            std::wstring tail = win32::filename_wide(resolved_dir);
            if (!iequals_ascii(wide_to_utf8(tail), *subfolder)) {
                resolved_dir = win32::join_path(resolved_dir, sub_w);
            }
        }
    }

    uint64_t def_segs = cur_settings.get("maxSegments").as_uint64(8);
    uint64_t max_segs = options.contains("maxSegments") && options.get("maxSegments").is_number()
        ? options.get("maxSegments").as_uint64(def_segs)
        : def_segs;
    max_segs = std::clamp<uint64_t>(max_segs, 1, 32);

    std::optional<std::string> sched_iso;
    if (options.get("scheduleTime").is_string()) {
        std::string st = trim_ascii(options.get("scheduleTime").as_string());
        if (!st.empty()) {
            if (!parse_iso_utc_epoch_ms(st)) {
                err_out = "Invalid scheduled start time";
                return std::nullopt;
            }
            sched_iso = st;
        }
    }

    bool start_immediate = options.get("startImmediate").as_bool(true);
    std::string expected_sha;
    if (options.get("sha256").is_string()) {
        auto norm = normalize_sha256(options.get("sha256").as_string(), &err_out);
        if (!norm) return std::nullopt;
        expected_sha = *norm;
    }

    std::string queue_name = trim_ascii(options.get("queueName").as_string("Main Queue"));
    if (queue_name.empty()) queue_name = "Main Queue";

    if (iequals_ascii(options.get("onDuplicate").as_string(), "overwrite")) {
        if (auto dup = find_duplicate_download(trim_ascii(url), clean_name, wide_to_utf8(resolved_dir))) {
            delete_download(dup->id, true);
        }
        win32::remove_file(win32::join_path(resolved_dir, utf8_to_wide(clean_name)));
    } else {
        // Starting a second transfer for the same destination would reopen the
        // same .syntax_tmp file in truncate mode and silently destroy the
        // partial bytes. Reuse the existing record so the download continues
        // instead of appearing to restart from zero.
        const std::string clean_url = trim_ascii(url);
        const std::string dest_dir_utf8 = wide_to_utf8(resolved_dir);
        std::optional<Download> existing;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            for (const auto& d : downloads_) {
                if (d.url == clean_url &&
                    iequals_ascii(d.save_dir, dest_dir_utf8) &&
                    iequals_ascii(d.filename, clean_name) &&
                    d.status != "complete") {
                    existing = d;
                    break;
                }
            }
        }
        if (existing) {
            if (start_immediate && existing->status != "downloading") {
                std::string resume_err;
                resume_download(existing->id, nullptr, &resume_err);
            }
            return get_download(existing->id);
        }
    }

    // A different URL with the same destination name would reuse the same
    // temporary file and overwrite the other download's bytes. Pick a free
    // name instead of silently clobbering it.
    {
        const std::string dest_dir_utf8 = wide_to_utf8(resolved_dir);
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto in_use = [&](const std::string& name) {
            for (const auto& other : downloads_) {
                if (other.status != "complete" &&
                    iequals_ascii(other.save_dir, dest_dir_utf8) &&
                    iequals_ascii(other.filename, name)) {
                    return true;
                }
            }
            return false;
        };
        if (in_use(clean_name)) {
            std::string base = clean_name;
            std::string ext;
            size_t dot = base.find_last_of('.');
            if (dot != std::string::npos && dot > 0) {
                ext = base.substr(dot);
                base = base.substr(0, dot);
            }
            for (int n = 2; n < 1000; ++n) {
                std::string candidate = base + " (" + std::to_string(n) + ")" + ext;
                if (!in_use(candidate)) {
                    clean_name = candidate;
                    break;
                }
            }
        }
    }

    Download d;
    d.id = new_uuid_v4();
    d.url = trim_ascii(url);
    d.filename = clean_name;
    d.save_dir = wide_to_utf8(resolved_dir);
    d.category = category;
    d.date_added = now_iso_utc();
    d.resumable = stream;
    d.is_stream = stream;
    d.max_segments = max_segs;
    d.referrer = options.get("referrer").as_string();
    d.cookies = options.get("cookies").as_string();
    d.user_agent = options.get("userAgent").as_string();
    d.scheduled_time = sched_iso;
    d.name_locked = name_locked;
    d.expected_sha256 = expected_sha;
    d.description = options.get("description").as_string();
    d.queue_name = queue_name;
    d.auth_header = options.get("authHeader").as_string();
    d.media_format = options.get("mediaFormat").as_string();
    d.embed_thumbnail = options.get("embedThumbnail").as_bool(false);
    d.write_subtitles = options.get("writeSubtitles").as_bool(false);

    if (sched_iso) {
        d.status = "scheduled";
        d.stage = "Scheduled";
    } else if (start_immediate) {
        d.status = "queued";
        d.stage = "Queued";
    } else {
        d.status = "paused";
        d.stage = "Ready to start";
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        downloads_.push_back(d);
    }
    persist_all();
    {
        auto cb = copy_callbacks();
        if (cb.on_new) cb.on_new(d);
    }
    cancel_pending_shutdown();

    if (sched_iso) {
        if (!schedule_download(d.id, *sched_iso, err_out)) return std::nullopt;
    } else if (start_immediate) {
        start_download(d.id, &err_out);
    }
    return get_download(d.id);
}

bool DownloadEngine::start_download(const std::string& id, std::string* err_out) {
    auto existing = get_download(id);
    if (!existing) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    if (existing->status != "complete" && existing->status != "cancelled") {
        cancel_pending_shutdown();
    }
    if (existing->status == "complete" || existing->status == "cancelled" || existing->status == "downloading") {
        return true;
    }

    stop_task(id, kControlPause);
    existing = get_download(id);
    if (!existing || existing->status == "complete" || existing->status == "cancelled") return true;

    // Never discard partial progress here: run_download re-probes the server
    // from the exact resume offset and only resets when the bytes genuinely
    // cannot be reused (changed file, no range support).

    std::lock_guard<std::mutex> s_lock(start_mutex_);
    size_t max_concurrent = 3;
    size_t active_count = 0;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        max_concurrent = static_cast<size_t>(std::max<int64_t>(1, settings_.get("maxConcurrent").as_int(3)));
        for (const auto& d : downloads_) {
            if (d.id != id && d.status == "downloading") ++active_count;
        }
    }

    if (active_count >= max_concurrent) {
        mutate_download(id, [](Download& cur) {
            cur.status = "queued";
            cur.stage = "Queued";
            cur.scheduled_time.reset();
        }, true);
        return true;
    }

    auto control = std::make_shared<std::atomic<uint8_t>>(kControlRunning);
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        controls_[id] = control;
    }

    auto started_snap = mutate_download(id, [](Download& cur) {
        cur.status = "downloading";
        cur.stage = cur.is_stream ? "Preparing video" : "Connecting";
        cur.error.reset();
        cur.scheduled_time.reset();
    }, true);

    if (started_snap) {
        auto cb = copy_callbacks();
        if (cb.on_progress) cb.on_progress(*started_snap);
        notify_speed();
    }

    std::thread worker([this, id, control]() {
        std::string run_err;
        bool ok = run_download(id, control, run_err);
        if (ok) {
            auto cur = get_download(id);
            if (cur && cur->status == "downloading") {
                auto done = mutate_download(id, [](Download& d) {
                    d.status = "complete";
                    d.progress = 100.0;
                    d.speed = 0;
                    d.date_completed = now_iso_utc();
                }, true);
                if (done) {
                    auto cb = copy_callbacks();
                    if (cb.on_complete) cb.on_complete(*done);
                    JsonValue cur_s = get_settings();
                    Download completed_dl = *done;
                    track_helper(std::thread([cur_s, completed_dl]() {
                        run_post_download_hooks(cur_s, completed_dl);
                    }));
                    // Check queue-level completion action
                    std::string qname = completed_dl.queue_name.empty() ? "Main Queue" : completed_dl.queue_name;
                    bool q_still_busy = false;
                    {
                        std::lock_guard<std::mutex> lock(state_mutex_);
                        for (const auto& item : downloads_) {
                            std::string iq = item.queue_name.empty() ? "Main Queue" : item.queue_name;
                            if (iq == qname && (item.status == "downloading" || item.status == "queued")) {
                                q_still_busy = true;
                                break;
                            }
                        }
                    }
                    if (!q_still_busy) {
                        for (const auto& qc : get_queues()) {
                            if (qc.name == qname) {
                                if (qc.post_action == "beep") {
                                    MessageBeep(MB_ICONASTERISK);
                                } else if (qc.post_action == "sleep") {
                                    run_hidden_process(L"rundll32.exe powrprof.dll,SetSuspendState 0,1,0");
                                } else if (qc.post_action == "shutdown") {
                                    run_hidden_process(L"shutdown.exe /s /t 60 /c \"Syntax Downloader finished queue.\"");
                                }
                                break;
                            }
                        }
                    }
                }
            }
        } else {
            auto cur = get_download(id);
            if (cur && cur->status == "downloading") {
                auto failed = mutate_download(id, [&](Download& d) {
                    d.status = "error";
                    d.stage = "Error";
                    d.error = run_err;
                    d.speed = 0;
                }, true);
                if (failed) {
                    auto cb = copy_callbacks();
                    if (cb.on_error) cb.on_error(*failed);
                }
            }
        }

        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            controls_.erase(id);
            speed_meters_.erase(id);
        }
        notify_speed();
        if (!stopping_.load(std::memory_order_seq_cst)) {
            start_next_queued();
            maybe_shutdown_after_complete();
        }
    });

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto old = tasks_.find(id);
        if (old != tasks_.end() && old->second.joinable()) {
            track_helper(std::move(old->second));
        }
        tasks_[id] = std::move(worker);
    }
    return true;
}

void DownloadEngine::start_next_queued() {
    auto queues = get_queues();
    std::vector<std::string> to_start;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        size_t global_max = static_cast<size_t>(std::max<int64_t>(1, settings_.get("maxConcurrent").as_int(3)));
        size_t active_total = 0;
        std::map<std::string, size_t> active_per_q;
        for (const auto& d : downloads_) {
            if (d.status == "downloading") {
                ++active_total;
                std::string qn = d.queue_name.empty() ? "Main Queue" : d.queue_name;
                active_per_q[qn]++;
            }
        }
        auto q_limit = [&](const std::string& qn) -> size_t {
            for (const auto& q : queues) {
                if (q.name == qn) return static_cast<size_t>(std::max(1, q.max_concurrent));
            }
            return global_max;
        };
        for (const auto& d : downloads_) {
            if (active_total + to_start.size() >= global_max) break;
            if (d.status != "queued") continue;
            std::string qn = d.queue_name.empty() ? "Main Queue" : d.queue_name;
            size_t qmax = q_limit(qn);
            if (active_per_q[qn] < qmax) {
                active_per_q[qn]++;
                to_start.push_back(d.id);
            }
        }
    }
    for (const auto& id : to_start) {
        start_download(id);
    }
}

bool DownloadEngine::run_download(const std::string& id,
                                  const std::shared_ptr<std::atomic<uint8_t>>& control,
                                  std::string& err_out) {
    auto opt = get_download(id);
    if (!opt) {
        err_out = "Download not found";
        return false;
    }
    Download d = *opt;
    std::wstring dest_dir = utf8_to_wide(d.save_dir);
    if (!win32::create_directories(dest_dir, &err_out)) {
        err_out = "Could not create download directory: " + err_out;
        return false;
    }
    if (d.is_stream) {
        return run_media_download(*this, id, *control, d, dest_dir, err_out);
    }

    ProbeInfo probe;
    bool cancelled = false;

    uint64_t resume_offset = 0;
    if (!d.is_stream) {
        for (const auto& seg : d.segments) resume_offset += seg.downloaded;
        resume_offset = std::max(resume_offset, d.downloaded_size);
    }

    if (!probe_remote(d, *control, probe, cancelled, err_out, resume_offset)) {
        if (cancelled) return true;
        return false;
    }
    if (cancelled) return true;

    if (!d.name_locked && d.downloaded_size == 0 && probe.filename) {
        std::string cand = sanitize_filename(*probe.filename);
        if (cand != "download" && cand != d.filename) {
            d.filename = cand;
            d.category = category_for(d.filename);
        }
    }

    bool restarting = false;
    if (should_reset_resume(d, probe)) {
        restarting = resume_offset > 0 && !d.is_stream;
        d.downloaded_size = 0;
        d.progress = 0.0;
        d.total_size = probe.total_size;
        d.resumable = probe.supports_ranges;
        size_t cfg_segs = static_cast<size_t>(std::clamp<uint64_t>(d.max_segments, 1, 32));
        size_t seg_count = 1;
        if (probe.supports_ranges && probe.total_size > 256ULL * 1024ULL) {
            size_t useful = static_cast<size_t>(std::max<uint64_t>(1, (probe.total_size + 1048575ULL) / 1048576ULL));
            seg_count = std::min(cfg_segs, useful);
        }
        d.segments = allocate_segments(probe.total_size, seg_count);
    } else {
        uint64_t sum = 0;
        for (auto& seg : d.segments) {
            uint64_t len = (seg.end >= seg.start) ? (seg.end - seg.start + 1) : 0;
            if (d.total_size > 0) seg.downloaded = std::min(seg.downloaded, len);
            sum += seg.downloaded;
        }
        d.downloaded_size = sum;
        d.total_size = probe.total_size;
        d.resumable = true;
    }

    d.mime_type = probe.mime_type;
    d.etag = probe.etag;
    d.last_modified = probe.last_modified;
    d.error.reset();

    std::wstring tmp_path = win32::join_path(dest_dir, utf8_to_wide(d.filename + ".syntax_tmp"));
    bool resume_exists = win32::file_exists(tmp_path);
    bool partial_missing = false;
    if (d.downloaded_size > 0 && !resume_exists) {
        partial_missing = true;
        d.downloaded_size = 0;
        d.progress = 0.0;
        for (auto& s : d.segments) s.downloaded = 0;
    } else if (d.downloaded_size > 0) {
        // A truncated partial file cannot back the recorded offsets; writing at
        // them would leave a zero-filled hole in the finished file.
        uint64_t file_bytes = 0;
        if (win32::get_file_size(tmp_path, file_bytes) && file_bytes < d.downloaded_size) {
            partial_missing = true;
            d.downloaded_size = 0;
            d.progress = 0.0;
            for (auto& s : d.segments) s.downloaded = 0;
        }
    }

    mutate_download(id, [&](Download& cur) {
        cur.filename = d.filename;
        cur.category = d.category;
        cur.total_size = d.total_size;
        cur.downloaded_size = d.downloaded_size;
        cur.progress = d.progress;
        cur.resumable = d.resumable;
        cur.segments = d.segments;
        cur.mime_type = d.mime_type;
        cur.etag = d.etag;
        cur.last_modified = d.last_modified;
        cur.stage = restarting ? "Server cannot resume - restarting from 0%"
                  : (partial_missing ? "Partial file missing - restarting" : "Starting transfer");
    }, true);

    auto file = std::make_shared<win32::Win32File>();
    auto open_mode = (d.downloaded_size > 0 && resume_exists)
        ? win32::Win32File::OpenMode::WriteExisting
        : win32::Win32File::OpenMode::WriteCreateTruncate;
    if (!file->open(tmp_path, open_mode, true, &err_out)) {
        err_out = "Could not open temporary file: " + err_out;
        return false;
    }
    if (d.total_size > 0) {
        if (!file->set_length(d.total_size, &err_out)) {
            err_out = "Could not preallocate download file: " + err_out;
            return false;
        }
    }

    auto started = std::chrono::steady_clock::now();
    uint64_t initial_downloaded_size = d.downloaded_size;
    auto speed_meter = std::make_shared<SpeedMeter>(d.downloaded_size);
    register_speed_meter(id, speed_meter);
    auto last_emit_mtx = std::make_shared<std::mutex>();
    auto last_emit = std::make_shared<std::chrono::steady_clock::time_point>(
        started - std::chrono::milliseconds(kProgressEventIntervalMs));
    auto last_persist_mtx = std::make_shared<std::mutex>();
    auto last_persist = std::make_shared<std::chrono::steady_clock::time_point>(
        started - std::chrono::milliseconds(kProgressPersistIntervalMs));

    std::atomic<uint8_t> any_failed{0};
    std::mutex err_mtx;
    std::string worker_err;
    bool ranged = d.resumable && d.total_size > 0;
    struct SegSlot {
        size_t index = 0;
        uint64_t start = 0;
        uint64_t next_offset = 0;
        uint64_t end = 0;
        bool assigned = false;
        bool done = false;
    };
    struct SegCoord {
        std::mutex mtx;
        std::vector<SegSlot> slots;
        size_t next_index = 0;
    };
    auto coord = std::make_shared<SegCoord>();
    for (const auto& s : d.segments) {
        uint64_t seg_len = (s.end >= s.start) ? (s.end - s.start + 1) : 0;
        bool done = (d.total_size > 0 && s.downloaded >= seg_len);
        SegSlot sl;
        sl.index = s.index;
        sl.start = s.start;
        sl.next_offset = ranged ? (s.start + s.downloaded) : 0;
        sl.end = s.end;
        sl.assigned = done;
        sl.done = done;
        coord->slots.push_back(sl);
        coord->next_index = std::max(coord->next_index, s.index + 1);
    }

    size_t worker_count = 0;
    for (const auto& sl : coord->slots) {
        if (!sl.done) ++worker_count;
    }
    if (ranged && worker_count > 0 && d.total_size > 1024ULL * 1024ULL) {
        size_t max_w = static_cast<size_t>(std::clamp<uint64_t>(d.max_segments, 1, 32));
        worker_count = std::max(worker_count, std::min(max_w, static_cast<size_t>(d.total_size / (512ULL * 1024ULL))));
        worker_count = std::min(worker_count, max_w);
    }

    std::vector<std::thread> workers;
    workers.reserve(worker_count);

    for (size_t wi = 0; wi < worker_count; ++wi) {
        workers.emplace_back([&]() {
            auto fail = [&](const std::string& msg) {
                if (any_failed.exchange(1, std::memory_order_seq_cst) == 0) {
                    std::lock_guard<std::mutex> lock(err_mtx);
                    worker_err = msg;
                }
            };

            while (control->load(std::memory_order_seq_cst) == kControlRunning &&
                   any_failed.load(std::memory_order_seq_cst) == 0) {
                size_t my_slot = SIZE_MAX;
                bool created_new_segment = false;
                size_t new_seg_idx = 0;
                uint64_t new_seg_start = 0;
                uint64_t new_seg_end = 0;
                size_t victim_idx = 0;
                uint64_t victim_new_end = 0;

                {
                    std::lock_guard<std::mutex> lock(coord->mtx);
                    for (size_t i = 0; i < coord->slots.size(); ++i) {
                        if (!coord->slots[i].assigned && !coord->slots[i].done) {
                            coord->slots[i].assigned = true;
                            my_slot = i;
                            break;
                        }
                    }
                    // Dynamic IDM-style work stealing: split largest slow active segment if >= 512 KB remains
                    if (my_slot == SIZE_MAX && ranged) {
                        size_t best_i = SIZE_MAX;
                        uint64_t best_rem = 0;
                        for (size_t i = 0; i < coord->slots.size(); ++i) {
                            const auto& s = coord->slots[i];
                            if (s.done || s.end < s.next_offset) continue;
                            uint64_t rem = s.end - s.next_offset + 1;
                            if (rem >= 512ULL * 1024ULL && rem > best_rem) {
                                best_rem = rem;
                                best_i = i;
                            }
                        }
                        if (best_i != SIZE_MAX) {
                            auto& vic = coord->slots[best_i];
                            uint64_t old_end = vic.end;
                            uint64_t mid = vic.next_offset + (best_rem / 2);
                            if (mid > vic.next_offset && mid <= old_end) {
                                vic.end = mid - 1;
                                victim_idx = vic.index;
                                victim_new_end = vic.end;

                                SegSlot ns;
                                ns.index = coord->next_index++;
                                ns.start = mid;
                                ns.next_offset = mid;
                                ns.end = old_end;
                                ns.assigned = true;
                                ns.done = false;
                                new_seg_idx = ns.index;
                                new_seg_start = mid;
                                new_seg_end = old_end;
                                my_slot = coord->slots.size();
                                coord->slots.push_back(ns);
                                created_new_segment = true;
                            }
                        }
                    }
                }

                if (my_slot == SIZE_MAX) {
                    return; // No work left to do or steal
                }

                if (created_new_segment) {
                    mutate_download(id, [&](Download& cur) {
                        for (auto& s : cur.segments) {
                            if (s.index == victim_idx) {
                                s.end = victim_new_end;
                                uint64_t slen = (s.end >= s.start) ? (s.end - s.start + 1) : 0;
                                s.downloaded = std::min(s.downloaded, slen);
                                break;
                            }
                        }
                        cur.segments.push_back(Segment{new_seg_idx, new_seg_start, new_seg_end, 0});
                    }, false);
                }

                bool slot_done = false;
                for (size_t attempt = 0; attempt < kMaxSegmentAttempts; ++attempt) {
                    if (control->load(std::memory_order_seq_cst) != kControlRunning ||
                        any_failed.load(std::memory_order_seq_cst) != 0) {
                        return;
                    }

                    size_t seg_index = 0;
                    uint64_t range_start = 0;
                    uint64_t req_end = 0;
                    {
                        std::lock_guard<std::mutex> lock(coord->mtx);
                        const auto& sl = coord->slots[my_slot];
                        seg_index = sl.index;
                        range_start = sl.next_offset;
                        req_end = sl.end;
                        if (ranged && range_start > req_end) {
                            coord->slots[my_slot].done = true;
                            slot_done = true;
                        }
                    }
                    if (slot_done) break;

                    HttpRequest req;
                    req.method = "GET";
                    req.url = d.url;
                    req.connect_timeout_ms = kDownloadConnectTimeoutMs;
                    req.read_timeout_ms = kDownloadReadTimeoutMs;
                    apply_download_headers(req, d);
                    if (ranged) {
                        req.headers.emplace_back("Range",
                            "bytes=" + std::to_string(range_start) + "-" + std::to_string(req_end));
                    }

                    uint64_t response_end = req_end;
                    uint64_t expected_attempt = d.total_size > 0 ? (d.total_size - range_start) : UINT64_MAX;
                    uint64_t attempt_written = 0;
                    bool header_rejected = false;
                    bool retry_after_wait = false;
                    bool stopped_on_split = false;
                    int retry_ms = retry_delay_ms(attempt);

                    HttpResult res = http_execute(
                        req, control.get(),
                        [&](const HttpResponse& resp, std::string& cb_err) -> bool {
                            if (ranged) {
                                if (resp.status_code != 206) {
                                    if (retryable_http_status(resp.status_code) && attempt + 1 < kMaxSegmentAttempts) {
                                        retry_after_wait = true;
                                        retry_ms = retry_after_delay_ms(resp.header("retry-after")).value_or(retry_ms);
                                        header_rejected = true;
                                        return false;
                                    }
                                    cb_err = "Server did not honor byte range (HTTP " + std::to_string(resp.status_code) + ")";
                                    return false;
                                }
                                auto cr_hdr = resp.header("content-range");
                                auto cr = cr_hdr ? parse_content_range(*cr_hdr) : std::nullopt;
                                if (!cr) {
                                    cb_err = "Server returned a malformed byte range";
                                    return false;
                                }
                                if (cr->start != range_start || cr->end < cr->start) {
                                    cb_err = "Server returned an unexpected byte range";
                                    return false;
                                }
                                if (cr->end > req_end) {
                                    cb_err = "Server sent more data than requested";
                                    return false;
                                }
                                if (cr->total && *cr->total != d.total_size) {
                                    cb_err = "The remote file changed while the download was running";
                                    return false;
                                }
                                response_end = cr->end;
                                expected_attempt = response_end - range_start + 1;
                            } else if (!resp.is_success()) {
                                if (retryable_http_status(resp.status_code) && attempt + 1 < kMaxSegmentAttempts) {
                                    retry_after_wait = true;
                                    retry_ms = retry_after_delay_ms(resp.header("retry-after")).value_or(retry_ms);
                                    header_rejected = true;
                                    return false;
                                }
                                cb_err = "Server returned HTTP " + std::to_string(resp.status_code);
                                return false;
                            }
                            return true;
                        },
                        [&](const uint8_t* chunk, size_t len, std::string& cb_err) -> bool {
                            if (control->load(std::memory_order_seq_cst) != kControlRunning ||
                                any_failed.load(std::memory_order_seq_cst) != 0) {
                                return false;
                            }
                            uint64_t count = static_cast<uint64_t>(len);
                            uint64_t write_off = 0;
                            size_t write_len = len;
                            bool reached_end_of_slice = false;

                            if (ranged) {
                                std::lock_guard<std::mutex> lock(coord->mtx);
                                auto& sl = coord->slots[my_slot];
                                uint64_t rem = (sl.next_offset <= sl.end) ? (sl.end - sl.next_offset + 1) : 0;
                                if (rem == 0) {
                                    stopped_on_split = true;
                                    return false;
                                }
                                if (count > rem) {
                                    // Stop cleanly at shrunk end (or reject un-split server overflow)
                                    if (sl.end < req_end) {
                                        write_len = static_cast<size_t>(rem);
                                        count = rem;
                                        reached_end_of_slice = true;
                                    } else {
                                        cb_err = "Server sent more data than requested";
                                        return false;
                                    }
                                } else if (count == rem && sl.end < req_end) {
                                    reached_end_of_slice = true;
                                }
                                write_off = sl.next_offset;
                                sl.next_offset += count;
                            } else {
                                if (d.total_size > 0 && attempt_written + count > d.total_size) {
                                    cb_err = "Server sent more data than expected";
                                    return false;
                                }
                                write_off = range_start + attempt_written;
                                std::lock_guard<std::mutex> lock(coord->mtx);
                                coord->slots[my_slot].next_offset = write_off + count;
                            }

                            std::string io_err;
                            if (!file->write_at(write_off, chunk, write_len, &io_err)) {
                                cb_err = "Disk write failed: " + io_err;
                                return false;
                            }
                            attempt_written += count;

                            auto snap = mutate_download(id, [&](Download& cur) {
                                cur.stage = "Downloading";
                                for (auto& s : cur.segments) {
                                    if (s.index == seg_index) {
                                        s.downloaded += count;
                                        if (cur.total_size > 0) {
                                            uint64_t slen = (s.end >= s.start) ? (s.end - s.start + 1) : 0;
                                            s.downloaded = std::min(s.downloaded, slen);
                                        }
                                        break;
                                    }
                                }
                                uint64_t tot_dl = 0;
                                for (const auto& s : cur.segments) tot_dl += s.downloaded;
                                cur.downloaded_size = tot_dl;
                                cur.progress = cur.total_size > 0
                                    ? std::min(100.0, static_cast<double>(tot_dl) / static_cast<double>(cur.total_size) * 100.0)
                                    : 0.0;
                                cur.speed = speed_meter->sample(cur.downloaded_size);
                            }, false);

                            uint64_t lim = current_speed_limit();
                            if (!rate_limiter_.consume(count, lim, *control)) {
                                return false;
                            }

                            if (snap) {
                                bool due = false;
                                auto now = std::chrono::steady_clock::now();
                                {
                                    std::lock_guard<std::mutex> lock(*last_emit_mtx);
                                    bool finished = snap->total_size > 0 && snap->downloaded_size >= snap->total_size;
                                    if (finished || std::chrono::duration_cast<std::chrono::milliseconds>(now - *last_emit).count() >= kProgressEventIntervalMs) {
                                        *last_emit = now;
                                        due = true;
                                    }
                                }
                                if (due) {
                                    notify_progress(*snap);
                                    notify_speed();
                                }
                            }

                            bool do_persist = false;
                            {
                                std::lock_guard<std::mutex> lock(*last_persist_mtx);
                                auto now = std::chrono::steady_clock::now();
                                if (std::chrono::duration_cast<std::chrono::milliseconds>(now - *last_persist).count() >= kProgressPersistIntervalMs) {
                                    *last_persist = now;
                                    do_persist = true;
                                }
                            }
                            if (do_persist) persist_downloads();
                            if (reached_end_of_slice) {
                                stopped_on_split = true;
                                return false;
                            }
                            return true;
                        },
                        nullptr);

                    if (control->load(std::memory_order_seq_cst) != kControlRunning ||
                        any_failed.load(std::memory_order_seq_cst) != 0) {
                        return;
                    }

                    if (header_rejected && retry_after_wait) {
                        if (!wait_with_delay(*control, retry_ms)) return;
                        continue;
                    }

                    if (!res.ok && !stopped_on_split) {
                        if (!ranged) {
                            file->set_length(d.total_size);
                            {
                                std::lock_guard<std::mutex> lock(coord->mtx);
                                coord->slots[my_slot].next_offset = 0;
                            }
                            mutate_download(id, [](Download& cur) {
                                cur.downloaded_size = 0;
                                cur.progress = 0.0;
                                cur.speed = 0;
                                for (auto& s : cur.segments) s.downloaded = 0;
                            }, true);
                            speed_meter->reset(0);
                        }
                        if ((res.is_timeout || res.is_connect_error) && attempt + 1 < kMaxSegmentAttempts) {
                            if (!wait_with_delay(*control, retry_delay_ms(attempt))) return;
                            continue;
                        }
                        fail(res.error.empty() ? "HTTP segment transfer failed" : res.error);
                        return;
                    }

                    bool cur_slice_complete = false;
                    uint64_t cur_end_snapshot = req_end;
                    {
                        std::lock_guard<std::mutex> lock(coord->mtx);
                        cur_end_snapshot = coord->slots[my_slot].end;
                        if (ranged) {
                            cur_slice_complete = (coord->slots[my_slot].next_offset > cur_end_snapshot);
                        } else {
                            cur_slice_complete = (d.total_size == 0 || attempt_written >= d.total_size);
                        }
                        if (cur_slice_complete) coord->slots[my_slot].done = true;
                    }

                    bool incomplete = !cur_slice_complete && !stopped_on_split &&
                        (ranged ? (attempt_written < expected_attempt) : (d.total_size > 0 && attempt_written < d.total_size));
                    if (incomplete) {
                        if (!ranged) {
                            file->set_length(d.total_size);
                            {
                                std::lock_guard<std::mutex> lock(coord->mtx);
                                coord->slots[my_slot].next_offset = 0;
                            }
                            mutate_download(id, [](Download& cur) {
                                cur.downloaded_size = 0;
                                cur.progress = 0.0;
                                cur.speed = 0;
                                for (auto& s : cur.segments) s.downloaded = 0;
                            }, true);
                            speed_meter->reset(0);
                        }
                        if (attempt + 1 < kMaxSegmentAttempts) {
                            if (!wait_with_delay(*control, retry_delay_ms(attempt))) return;
                            continue;
                        }
                        fail(ranged ? "The server returned an incomplete byte range" : "The server returned an incomplete download");
                        return;
                    }

                    if (!cur_slice_complete && ranged && response_end < cur_end_snapshot) {
                        if (attempt + 1 < kMaxSegmentAttempts) {
                            if (!wait_with_delay(*control, retry_delay_ms(attempt))) return;
                            continue;
                        }
                        continue;
                    }
                    slot_done = true;
                    break;
                }
                if (!slot_done) {
                    fail("Download segment exhausted its retry attempts");
                    return;
                }
            }
        });
    }

    for (auto& w : workers) {
        if (w.joinable()) w.join();
    }

    if (any_failed.load(std::memory_order_seq_cst) != 0) {
        file->close();
        err_out = worker_err;
        return false;
    }

    uint8_t ctrl = control->load(std::memory_order_seq_cst);
    if (ctrl == kControlPause) {
        file->flush();
        file->close();
        rate_limiter_.reset();
        auto paused = mutate_download(id, [](Download& cur) {
            cur.status = "paused";
            cur.stage = "Paused";
            cur.speed = 0;
        }, true);
        if (paused) {
            auto cb = copy_callbacks();
            if (cb.on_paused) cb.on_paused(*paused);
        }
        return true;
    }
    if (ctrl == kControlCancel) {
        file->close();
        rate_limiter_.reset();
        // Keep the partial file: cancelled downloads stay resumable (resume_download
        // accepts "cancelled"), and only an explicit delete removes the bytes.
        auto cancelled_snap = mutate_download(id, [](Download& cur) {
            cur.status = "cancelled";
            cur.stage = "Cancelled";
            cur.speed = 0;
        }, true);
        if (cancelled_snap) {
            auto cb = copy_callbacks();
            if (cb.on_cancelled) cb.on_cancelled(*cancelled_snap);
        }
        return true;
    }

    auto current = get_download(id);
    if (!current) {
        file->close();
        err_out = "Download disappeared";
        return false;
    }
    if (current->total_size > 0 && current->downloaded_size != current->total_size) {
        file->close();
        err_out = "Downloaded " + std::to_string(current->downloaded_size) +
                  " of " + std::to_string(current->total_size) + " bytes";
        return false;
    }

    uint64_t final_size = current->total_size > 0 ? current->total_size : current->downloaded_size;
    if (current->total_size == 0) {
        if (!file->set_length(final_size, &err_out)) {
            file->close();
            err_out = "Could not trim downloaded file: " + err_out;
            return false;
        }
    }
    if (!file->flush(&err_out)) {
        file->close();
        err_out = "Could not flush download file: " + err_out;
        return false;
    }
    file->close();

    std::wstring final_path = win32::unique_destination(dest_dir, utf8_to_wide(d.filename));
    if (!win32::move_file_replace(tmp_path, final_path, &err_out)) {
        err_out = "Could not finalize download: " + err_out;
        return false;
    }
    std::string final_name = wide_to_utf8(win32::filename_wide(final_path));
    double elapsed = std::max(0.001, std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
    uint64_t avg_speed = final_size >= initial_downloaded_size
        ? static_cast<uint64_t>(static_cast<double>(final_size - initial_downloaded_size) / elapsed)
        : 0;

    bool hash_verified = false;
    if (!d.expected_sha256.empty()) {
        std::string hash_err;
        auto actual = sha256_file(final_path, &hash_err);
        if (!actual) {
            err_out = "SHA-256 verification failed: " + hash_err;
            return false;
        }
        if (!iequals_ascii(*actual, d.expected_sha256)) {
            mutate_download(id, [&](Download& cur) {
                cur.filename = final_name;
                cur.category = category_for(final_name);
                cur.total_size = final_size;
                cur.downloaded_size = final_size;
                cur.progress = 100.0;
                cur.speed = 0;
                cur.hash_verified = false;
                cur.stage = "Checksum mismatch";
            }, true);
            win32::remove_file(final_path);
            err_out = "SHA-256 verification failed: expected " + d.expected_sha256 + ", got " + *actual;
            return false;
        }
        hash_verified = true;
    }

    mutate_download(id, [&](Download& cur) {
        cur.filename = final_name;
        cur.category = category_for(final_name);
        cur.total_size = final_size;
        cur.downloaded_size = final_size;
        cur.progress = 100.0;
        cur.speed = 0;
        cur.average_speed = avg_speed;
        cur.hash_verified = hash_verified;
        cur.error.reset();
        cur.stage = "Complete";
    }, true);
    return true;
}

bool DownloadEngine::pause_download(const std::string& id, Download* updated_out, std::string* err_out) {
    clear_schedule(id);
    auto cur = get_download(id);
    if (!cur) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    if (cur->status != "downloading" && cur->status != "queued" && cur->status != "scheduled") {
        if (updated_out) *updated_out = *cur;
        return true;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto it = controls_.find(id);
        if (it != controls_.end() && it->second) {
            it->second->store(kControlPause, std::memory_order_seq_cst);
        }
    }
    auto snap = mutate_download(id, [](Download& d) {
        if (d.status == "downloading" || d.status == "queued" || d.status == "scheduled") {
            d.status = "paused";
            d.stage = "Paused";
            d.scheduled_time.reset();
            d.speed = 0;
            d.error.reset();
        }
    }, true);
    if (snap) {
        if (updated_out) *updated_out = *snap;
        auto cb = copy_callbacks();
        if (cb.on_paused) cb.on_paused(*snap);
    }
    return true;
}

bool DownloadEngine::resume_download(const std::string& id, Download* updated_out, std::string* err_out) {
    auto cur = get_download(id);
    if (!cur) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    if (cur->status != "paused" && cur->status != "error" && cur->status != "queued" && cur->status != "cancelled") {
        if (updated_out) *updated_out = *cur;
        return true;
    }
    clear_schedule(id);
    stop_task(id, kControlPause);

    mutate_download(id, [](Download& d) {
        d.status = "queued";
        d.stage = "Queued";
        d.error.reset();
        d.scheduled_time.reset();
    }, true);

    {
        auto cb = copy_callbacks();
        if (cb.on_resumed) cb.on_resumed(id, "queued");
    }
    bool ok = start_download(id, err_out);
    if (updated_out) {
        if (auto after = get_download(id)) *updated_out = *after;
    }
    return ok;
}

bool DownloadEngine::cancel_download(const std::string& id, Download* updated_out, std::string* err_out) {
    clear_schedule(id);
    auto cur = get_download(id);
    if (!cur) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    if (cur->status == "complete" || cur->status == "cancelled") {
        if (updated_out) *updated_out = *cur;
        return true;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto it = controls_.find(id);
        if (it != controls_.end() && it->second) {
            it->second->store(kControlCancel, std::memory_order_seq_cst);
        }
    }
    auto snap = mutate_download(id, [](Download& d) {
        d.status = "cancelled";
        d.stage = "Cancelled";
        d.scheduled_time.reset();
        d.speed = 0;
    }, true);
    if (snap) {
        if (updated_out) *updated_out = *snap;
        auto cb = copy_callbacks();
        if (cb.on_cancelled) cb.on_cancelled(*snap);
    }
    return true;
}

void DownloadEngine::remove_download_partials(const Download& d) {
    std::wstring dir = utf8_to_wide(d.save_dir);
    // Another unfinished record may target the same temporary file. Removing
    // it here would erase bytes that record still needs for a resume.
    bool shared = false;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& other : downloads_) {
            if (other.id == d.id) continue;
            if (other.status != "complete" &&
                iequals_ascii(other.save_dir, d.save_dir) &&
                iequals_ascii(other.filename, d.filename)) {
                shared = true;
                break;
            }
        }
    }
    if (!shared) {
        win32::remove_file(win32::join_path(dir, utf8_to_wide(d.filename + ".syntax_tmp")));
    }
    if (d.is_stream) {
        remove_media_partials(dir, d.id);
    }
}

bool DownloadEngine::delete_download(const std::string& id, std::string* err_out) {
    return delete_download(id, false, err_out);
}

bool DownloadEngine::delete_download(const std::string& id, bool delete_file, std::string* err_out) {
    auto existing = get_download(id);
    if (!existing) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    clear_schedule(id);
    bool running = false;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto it = controls_.find(id);
        if (it != controls_.end() && it->second) {
            running = true;
            it->second->store(kControlCancel, std::memory_order_seq_cst);
        }
        downloads_.erase(
            std::remove_if(downloads_.begin(), downloads_.end(), [&](const Download& d) { return d.id == id; }),
            downloads_.end());
    }
    persist_all();
    auto cleanup_files = [this, delete_file](const Download& dl) {
        remove_download_partials(dl);
        if (delete_file && dl.status == "complete" && !dl.save_dir.empty() && !dl.filename.empty()) {
            win32::remove_file(win32::join_path(utf8_to_wide(dl.save_dir), utf8_to_wide(dl.filename)));
        }
    };
    if (running) {
        Download copy = *existing;
        track_helper(std::thread([this, id, copy, cleanup_files]() {
            stop_task(id, kControlCancel);
            cleanup_files(copy);
        }));
    } else {
        cleanup_files(*existing);
    }
    return true;
}

size_t DownloadEngine::clear_completed() {
    std::vector<Download> removed;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        auto it = downloads_.begin();
        while (it != downloads_.end()) {
            if (it->status == "complete" || it->status == "cancelled") {
                removed.push_back(*it);
                it = downloads_.erase(it);
            } else {
                ++it;
            }
        }
    }
    if (!removed.empty()) {
        persist_all();
        for (const auto& dl : removed) {
            clear_schedule(dl.id);
            remove_download_partials(dl);
        }
    }
    return removed.size();
}

void DownloadEngine::pause_all() {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            if (d.status == "downloading" || d.status == "queued" || d.status == "scheduled") {
                ids.push_back(d.id);
            }
        }
    }
    for (const auto& id : ids) pause_download(id);
}

void DownloadEngine::resume_all() {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            if (d.status == "paused" || d.status == "error" || d.status == "queued") {
                ids.push_back(d.id);
            }
        }
    }
    for (const auto& id : ids) resume_download(id);
}

void DownloadEngine::cancel_all() {
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            if (d.status == "downloading" || d.status == "queued" || d.status == "paused" || d.status == "scheduled") {
                ids.push_back(d.id);
            }
        }
    }
    for (const auto& id : ids) cancel_download(id);
}

bool DownloadEngine::schedule_download(const std::string& id, const std::string& start_time_iso, std::string& err_out) {
    auto target_ms = parse_iso_utc_epoch_ms(start_time_iso);
    if (!target_ms) {
        err_out = "Invalid scheduled start time";
        return false;
    }
    auto cur = get_download(id);
    if (!cur) {
        err_out = "Download not found";
        return false;
    }
    if (cur->status == "complete" || cur->status == "cancelled") {
        err_out = "Completed or cancelled downloads cannot be scheduled";
        return false;
    }
    stop_task(id, kControlPause);

    std::string token = new_uuid_v4();
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        schedule_tokens_[id] = token;
    }
    auto snap = mutate_download(id, [&](Download& d) {
        d.status = "scheduled";
        d.stage = "Scheduled";
        d.scheduled_time = start_time_iso;
        d.error.reset();
        d.speed = 0;
    }, true);
    if (snap) notify_progress(*snap);

    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    int64_t delay_ms = std::max<int64_t>(0, *target_ms - now_ms);

    track_helper(std::thread([this, id, token, delay_ms]() {
        int64_t elapsed = 0;
        while (elapsed < delay_ms && !stopping_.load(std::memory_order_seq_cst)) {
            int64_t step = std::min<int64_t>(250, delay_ms - elapsed);
            std::this_thread::sleep_for(std::chrono::milliseconds(step));
            elapsed += step;
            std::lock_guard<std::mutex> lock(state_mutex_);
            auto it = schedule_tokens_.find(id);
            if (it == schedule_tokens_.end() || it->second != token) return;
        }
        if (stopping_.load(std::memory_order_seq_cst)) return;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            auto it = schedule_tokens_.find(id);
            if (it == schedule_tokens_.end() || it->second != token) return;
            schedule_tokens_.erase(it);
        }
        auto d = get_download(id);
        if (!d || d->status != "scheduled") return;
        start_download(id);
    }));
    return true;
}

void DownloadEngine::restore_scheduled_downloads() {
    std::vector<std::pair<std::string, std::optional<std::string>>> list;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            if (d.status == "scheduled") list.emplace_back(d.id, d.scheduled_time);
        }
    }
    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    for (const auto& [id, st] : list) {
        bool future = false;
        if (st) {
            if (auto ms = parse_iso_utc_epoch_ms(*st); ms && *ms > now_ms) future = true;
        }
        std::string err;
        if (future && st) {
            schedule_download(id, *st, err);
        } else {
            start_download(id, &err);
        }
    }
}

bool DownloadEngine::set_speed_limit(uint64_t bytes_per_sec, std::string* err_out) {
    speed_limit_.store(bytes_per_sec, std::memory_order_seq_cst);
    JsonValue upd = JsonValue::object();
    upd.set("speedLimit", bytes_per_sec);
    update_settings(upd, err_out);
    return true;
}

EngineStats DownloadEngine::get_stats() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    EngineStats st{};
    st.total_downloads = downloads_.size();
    uint64_t speed_sum = 0;
    size_t speed_cnt = 0;
    for (const auto& d : downloads_) {
        if (d.status == "complete") {
            ++st.completed_downloads;
            ++st.total_files;
            st.total_downloaded += d.total_size;
            if (d.average_speed > 0) {
                speed_sum += d.average_speed;
                ++speed_cnt;
            }
            if (d.date_completed && is_iso_same_local_day_today(*d.date_completed)) {
                st.today_downloaded += (d.total_size > 0 ? d.total_size : d.downloaded_size);
            }
        } else if (d.status == "downloading") {
            ++st.active_downloads;
        } else if (d.status == "queued") {
            ++st.queued_downloads;
        }
    }
    st.avg_speed = speed_cnt > 0 ? (speed_sum / speed_cnt) : 0;
    return st;
}

bool DownloadEngine::export_downloads(const std::wstring& file_path, size_t& count_out, std::string& err_out) {
    auto list = get_downloads();
    JsonValue arr = JsonValue::array();
    for (auto& d : list) {
        d.cookies.clear();
        d.user_agent.clear();
        arr.push_back(d.to_json());
    }
    std::string body = arr.dump(2);
    if (!win32::write_bytes_atomic(file_path, body.data(), body.size(), &err_out)) {
        return false;
    }
    count_out = list.size();
    return true;
}

bool DownloadEngine::import_downloads(const std::wstring& file_path, size_t& count_out, std::string& err_out) {
    std::string raw;
    if (!win32::read_all_bytes(file_path, raw, &err_out)) return false;
    auto parsed = JsonValue::parse(raw, &err_out);
    if (!parsed || !parsed->is_array()) {
        if (err_out.empty()) err_out = "Invalid download export JSON";
        return false;
    }
    count_out = 0;
    for (const auto& item : parsed->as_array()) {
        std::string url = item.get("url").as_string();
        if (url.empty()) continue;
        std::optional<std::string> fn;
        if (item.get("filename").is_string()) fn = item.get("filename").as_string();
        std::optional<std::string> dir;
        if (item.get("saveDir").is_string()) dir = item.get("saveDir").as_string();
        JsonValue opts = JsonValue::object();
        opts.set("startImmediate", false);
        if (item.get("description").is_string()) opts.set("description", item.get("description"));
        std::string add_err;
        if (add_download(url, fn, dir, opts, add_err)) {
            ++count_out;
        }
    }
    return true;
}

bool DownloadEngine::download_extension_zip(std::wstring& saved_path_out, std::string& err_out) {
    std::string dir_str = get_settings().get("downloadDir").as_string();
    std::wstring dest_dir = dir_str.empty() ? win32::get_default_downloads_dir() : utf8_to_wide(dir_str);
    if (!win32::create_directories(dest_dir, &err_out)) return false;
    std::wstring target = win32::join_path(dest_dir, L"syntax-downloader-extension.zip");

    std::wstring src = win32::resolve_resource_path(L"assets\\syntax-downloader-extension.zip");
    if (!src.empty()) {
        if (!win32::copy_file_replace(src, target, &err_out)) return false;
        saved_path_out = target;
        return true;
    }

    // Fallback to embedded RCDATA resource (IDR_EXTENSION_ZIP = 201) for standalone portable EXE
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(201), RT_RCDATA);
    if (res) {
        HGLOBAL loaded = LoadResource(mod, res);
        DWORD sz = SizeofResource(mod, res);
        const void* ptr = loaded ? LockResource(loaded) : nullptr;
        if (ptr && sz > 0) {
            if (!win32::write_bytes_atomic(target, ptr, sz, &err_out)) return false;
            saved_path_out = target;
            return true;
        }
    }

    err_out = "Could not locate extension package resource";
    return false;
}

UpdateCheckResult DownloadEngine::check_for_updates() {
    UpdateCheckResult res;
    res.current_version = kAppVersion;

    std::string configured = get_settings().get("updateFeedUrl").as_string();
    if (trim_ascii(configured).empty()) {
        configured = "https://gist.githubusercontent.com/Harry2210/d461b829673780c2340d6e54b85d51a9/raw/Syntax%2520downloader%2520version.json";
    }
    std::string clean = normalize_update_feed_url(configured);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    std::string target = clean + (clean.find('?') != std::string::npos ? "&_t=" : "?_t=") + std::to_string(ms);

    HttpRequest req;
    req.method = "GET";
    req.url = target;
    req.connect_timeout_ms = 10000;
    req.read_timeout_ms = 12000;
    req.max_redirects = 10;
    req.headers.emplace_back("User-Agent", "Syntax-Downloader");
    req.headers.emplace_back("Cache-Control", "no-cache, no-store, must-revalidate");
    req.headers.emplace_back("Pragma", "no-cache");

    std::string body;
    HttpResult hr = http_execute(req, nullptr, nullptr, nullptr, &body);
    if (!hr.ok) {
        res.error = "Could not reach update server: " + hr.error;
        return res;
    }
    if (!hr.response.is_success()) {
        res.error = "Update server returned HTTP " + std::to_string(hr.response.status_code);
        return res;
    }
    std::string parse_err;
    auto payload = JsonValue::parse(body, &parse_err);
    if (!payload || !payload->is_object()) {
        res.error = "Invalid JSON response from update server: " + parse_err;
        return res;
    }

    res.ok = true;
    res.remote_version = payload->get("version").as_string();
    res.update_available = is_version_newer(res.remote_version, res.current_version);
    res.mandatory = payload->get("mandatory").as_bool(false);
    res.name = payload->get("name").as_string();
    res.pub_date = payload->contains("pub_date") ? payload->get("pub_date").as_string() : payload->get("pubDate").as_string();
    res.download_url = payload->get("downloadUrl").as_string();
    res.installer_url = payload->get("installerUrl").as_string();
    res.installer_sha256 = payload->get("sha256").as_string();
    for (const auto& item : payload->get("changelog").as_array()) {
        if (item.is_string()) res.changelog.push_back(item.as_string());
    }
    return res;
}

bool DownloadEngine::download_and_launch_update(
    const UpdateCheckResult& info,
    const std::atomic<uint8_t>* control,
    const std::function<void(uint64_t downloaded, uint64_t total)>& progress_cb,
    std::wstring& installer_path_out,
    std::string& err_out) {
    std::string target_url = !info.installer_url.empty() ? info.installer_url : info.download_url;
    if (target_url.empty()) {
        err_out = "No installer URL was provided in update metadata.";
        return false;
    }

    wchar_t tmp_buf[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp_buf);
    std::string fname = sanitize_filename(url_filename_from_url(target_url));
    if (fname.empty() || fname == "download") fname = "Syntax-Downloader-Setup.exe";
    std::wstring out_path = win32::join_path(tmp_buf, utf8_to_wide(fname));

    win32::Win32File f;
    if (!f.open(out_path, win32::Win32File::OpenMode::WriteCreateTruncate, false, &err_out)) {
        err_out = "Cannot create temporary installer file: " + err_out;
        return false;
    }

    uint64_t expected_total = 0;
    uint64_t received = 0;
    HttpRequest req;
    req.method = "GET";
    req.url = target_url;
    req.connect_timeout_ms = 15000;
    req.read_timeout_ms = 60000;
    req.max_redirects = 10;
    HttpResult hr = http_execute(
        req, control,
        [&](const HttpResponse& r, std::string& cb_err) -> bool {
            if (!r.is_success()) {
                cb_err = "Update server returned HTTP " + std::to_string(r.status_code);
                return false;
            }
            if (auto cl = r.header("content-length")) {
                expected_total = std::strtoull(cl->c_str(), nullptr, 10);
            }
            if (progress_cb) progress_cb(0, expected_total);
            return true;
        },
        [&](const uint8_t* data, size_t len, std::string& cb_err) -> bool {
            if (!f.write_seq(data, len, &cb_err)) return false;
            received += len;
            if (progress_cb) progress_cb(received, expected_total);
            return true;
        },
        nullptr);
    f.flush();
    f.close();

    if (!hr.ok) {
        win32::remove_file(out_path);
        err_out = hr.cancelled ? "Update download cancelled." : hr.error;
        return false;
    }
    if (!verify_pe_executable_file(out_path, err_out)) {
        win32::remove_file(out_path);
        return false;
    }
    if (!info.installer_sha256.empty()) {
        std::string norm_err;
        auto expected = normalize_sha256(info.installer_sha256, &norm_err);
        auto actual = sha256_file(out_path, &err_out);
        if (!actual) {
            win32::remove_file(out_path);
            return false;
        }
        if (expected && !iequals_ascii(*actual, *expected)) {
            win32::remove_file(out_path);
            err_out = "Update installer SHA-256 verification failed!";
            return false;
        }
    }
    installer_path_out = out_path;
    return true;
}

bool verify_pe_executable_file(const std::wstring& path, std::string& err_out) {
    uint64_t sz = 0;
    if (!win32::get_file_size(path, sz, &err_out)) {
        return false;
    }
    if (sz < 65536ULL) {
        err_out = "Downloaded update file is incomplete or not a valid installer.";
        return false;
    }
    win32::Win32File f;
    if (!f.open(path, win32::Win32File::OpenMode::ReadExisting, false, &err_out)) {
        return false;
    }
    uint8_t magic[2]{};
    size_t got = 0;
    if (!f.read_seq(magic, 2, got, &err_out) || got < 2 || magic[0] != 'M' || magic[1] != 'Z') {
        err_out = "Downloaded update is not a valid Windows executable (.exe).";
        return false;
    }
    return true;
}

std::string build_in_app_update_script(
    const std::string& installer_path_utf8,
    const std::string& install_dir_utf8,
    const std::string& relaunch_exe_utf8,
    bool has_uninstaller) {
    std::string script = "@echo off\r\n"
                         "ping 127.0.0.1 -n 3 >nul\r\n";
    if (has_uninstaller && !install_dir_utf8.empty()) {
        script += "\"" + installer_path_utf8 + "\" /S /D=" + install_dir_utf8 + "\r\n";
    } else {
        script += "\"" + installer_path_utf8 + "\" /S\r\n";
    }
    script += "del /f /q \"" + installer_path_utf8 + "\" >nul 2>&1\r\n";
    if (!relaunch_exe_utf8.empty()) {
        script += "start \"\" \"" + relaunch_exe_utf8 + "\"\r\n";
    }
    script += "del /f /q \"%~f0\" >nul 2>&1\r\n";
    return script;
}

bool DownloadEngine::launch_in_app_update_installer(const std::wstring& installer_path, std::string& err_out) {
    if (!win32::file_exists(installer_path)) {
        err_out = "Downloaded installer file is missing.";
        return false;
    }

    std::wstring exe_path = win32::get_exe_path();
    std::wstring exe_dir = win32::dirname_wide(exe_path);
    bool has_uninst = !exe_dir.empty() && win32::file_exists(win32::join_path(exe_dir, L"Uninstall.exe"));

    std::wstring relaunch_exe = exe_path;
    if (!has_uninst) {
        wchar_t local_app[MAX_PATH]{};
        DWORD len = GetEnvironmentVariableW(L"LOCALAPPDATA", local_app, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            relaunch_exe = win32::join_path(
                win32::join_path(std::wstring(local_app), L"Programs\\Syntax Downloader"),
                L"syntax-downloader.exe");
        }
    }

    std::string script = build_in_app_update_script(
        wide_to_utf8(installer_path),
        wide_to_utf8(exe_dir),
        wide_to_utf8(relaunch_exe),
        has_uninst);

    wchar_t tmp_buf[MAX_PATH]{};
    GetTempPathW(MAX_PATH, tmp_buf);
    std::wstring script_path = win32::join_path(
        tmp_buf, L"syntax-update-" + std::to_wstring(GetCurrentProcessId()) + L".cmd");

    if (!win32::write_bytes_atomic(script_path, script.data(), script.size(), &err_out)) {
        err_out = "Could not prepare in-app updater script: " + err_out;
        return false;
    }

    std::wstring cmd = L"cmd.exe /d /c \"" + script_path + L"\"";
    if (!run_hidden_process(cmd)) {
        win32::remove_file(script_path);
        err_out = "Failed to start silent in-app updater process.";
        return false;
    }
    return true;
}

std::vector<QueueConfig> DownloadEngine::get_queues() {
    std::lock_guard<std::mutex> lock(state_mutex_);
    std::vector<QueueConfig> out;
    const auto& arr = settings_.get("queues");
    if (arr.is_array()) {
        for (const auto& q : arr.as_array()) {
            QueueConfig qc;
            qc.name = trim_ascii(q.get("name").as_string());
            if (qc.name.empty()) continue;
            qc.max_concurrent = static_cast<int>(std::clamp<int64_t>(q.get("maxConcurrent").as_int(3), 1, 16));
            qc.start_time = trim_ascii(q.get("startTime").as_string());
            qc.end_time = trim_ascii(q.get("endTime").as_string());
            qc.post_action = to_lower_ascii(trim_ascii(q.get("postAction").as_string("none")));
            out.push_back(std::move(qc));
        }
    }
    if (out.empty()) {
        out.push_back(QueueConfig{});
    }
    return out;
}

bool DownloadEngine::save_queues(const std::vector<QueueConfig>& queues, std::string* err_out) {
    JsonValue arr = JsonValue::array();
    bool has_main = false;
    for (const auto& qc : queues) {
        std::string nm = trim_ascii(qc.name);
        if (nm.empty()) continue;
        if (nm == "Main Queue") has_main = true;
        JsonValue o = JsonValue::object();
        o.set("name", nm);
        o.set("maxConcurrent", std::clamp(qc.max_concurrent, 1, 16));
        o.set("startTime", trim_ascii(qc.start_time));
        o.set("endTime", trim_ascii(qc.end_time));
        o.set("postAction", qc.post_action.empty() ? "none" : qc.post_action);
        arr.push_back(std::move(o));
    }
    if (!has_main) {
        JsonValue o = JsonValue::object();
        o.set("name", "Main Queue");
        o.set("maxConcurrent", 3);
        o.set("startTime", "");
        o.set("endTime", "");
        o.set("postAction", "none");
        arr.push_back(std::move(o));
    }
    JsonValue upd = JsonValue::object();
    upd.set("queues", std::move(arr));
    update_settings(upd, err_out);
    return true;
}

void DownloadEngine::start_queue(const std::string& queue_name) {
    std::string target = queue_name.empty() ? "Main Queue" : queue_name;
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (auto& d : downloads_) {
            std::string dq = d.queue_name.empty() ? "Main Queue" : d.queue_name;
            if (dq == target && (d.status == "paused" || d.status == "error" || d.status == "cancelled")) {
                d.status = "queued";
                d.stage = "Queued";
                d.error.reset();
                ids.push_back(d.id);
            }
        }
    }
    if (!ids.empty()) {
        persist_all();
        start_next_queued();
    }
}

void DownloadEngine::stop_queue(const std::string& queue_name) {
    std::string target = queue_name.empty() ? "Main Queue" : queue_name;
    std::vector<std::string> ids;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        for (const auto& d : downloads_) {
            std::string dq = d.queue_name.empty() ? "Main Queue" : d.queue_name;
            if (dq == target && (d.status == "downloading" || d.status == "queued" || d.status == "scheduled")) {
                ids.push_back(d.id);
            }
        }
    }
    for (const auto& id : ids) {
        pause_download(id);
    }
}

bool DownloadEngine::move_to_queue(const std::string& id, const std::string& queue_name, std::string* err_out) {
    std::string target = trim_ascii(queue_name).empty() ? "Main Queue" : trim_ascii(queue_name);
    auto snap = mutate_download(id, [&](Download& d) {
        d.queue_name = target;
    }, true);
    if (!snap) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    notify_progress(*snap);
    start_next_queued();
    return true;
}

bool DownloadEngine::refresh_download_url(const std::string& id, const std::string& new_url,
                                          std::string* err_out, bool auto_resume) {
    std::string clean = trim_ascii(new_url);
    if (!parse_url(clean)) {
        if (err_out) *err_out = "Invalid HTTP/HTTPS replacement URL";
        return false;
    }
    auto cur = get_download(id);
    if (!cur) {
        if (err_out) *err_out = "Download not found";
        return false;
    }
    if (cur->status == "downloading") {
        pause_download(id);
    }
    auto snap = mutate_download(id, [&](Download& d) {
        d.url = clean;
        d.error.reset();
        if (d.status == "error" || d.status == "cancelled") {
            d.status = "paused";
            d.stage = "URL refreshed";
        }
    }, true);
    if (snap) notify_progress(*snap);
    if (auto_resume) {
        return resume_download(id, nullptr, err_out);
    }
    return true;
}

std::optional<Download> DownloadEngine::find_duplicate_download(const std::string& url,
                                                                  const std::string& filename,
                                                                  const std::string& save_dir) {
    std::string clean_u = trim_ascii(url);
    std::lock_guard<std::mutex> lock(state_mutex_);
    for (const auto& d : downloads_) {
        if (!clean_u.empty() && d.url == clean_u) return d;
        if (!filename.empty() && !save_dir.empty() &&
            iequals_ascii(d.filename, filename) && iequals_ascii(d.save_dir, save_dir)) {
            return d;
        }
    }
    return std::nullopt;
}

bool DownloadEngine::export_url_list(const std::wstring& file_path, size_t& count_out, std::string& err_out) {
    auto list = get_downloads();
    bool ef2 = iequals_ascii(wide_to_utf8(win32::extension_wide(file_path)), ".ef2");
    std::string body;
    for (const auto& d : list) {
        if (ef2) {
            body += "<\r\n" + d.url + "\r\n>\r\n";
        } else {
            body += d.url + "\r\n";
        }
    }
    if (!win32::write_bytes_atomic(file_path, body.data(), body.size(), &err_out)) return false;
    count_out = list.size();
    return true;
}

bool DownloadEngine::import_url_list(const std::wstring& file_path, bool start_immediate, size_t& count_out, std::string& err_out) {
    std::string raw;
    if (!win32::read_all_bytes(file_path, raw, &err_out)) return false;
    auto urls = parse_batch_urls(raw, 500);
    count_out = 0;
    for (const auto& u : urls) {
        JsonValue opts = JsonValue::object();
        opts.set("startImmediate", start_immediate);
        std::string aerr;
        if (add_download(u, std::nullopt, std::nullopt, opts, aerr)) {
            ++count_out;
        }
    }
    return true;
}

} // namespace sdl::engine
