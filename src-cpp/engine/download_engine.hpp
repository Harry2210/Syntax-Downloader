#pragma once

#include "core/json.hpp"
#include "engine/download_types.hpp"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace sdl::engine {

struct EngineStats {
    uint64_t total_downloaded = 0;
    size_t total_files = 0;
    uint64_t avg_speed = 0;
    uint64_t today_downloaded = 0;
    size_t active_downloads = 0;
    size_t queued_downloads = 0;
    size_t completed_downloads = 0;
    size_t total_downloads = 0;
};

struct UpdateCheckResult {
    bool ok = false;
    bool update_available = false;
    bool mandatory = false;
    std::string error;
    std::string current_version;
    std::string remote_version;
    std::string name;
    std::string pub_date;
    std::string download_url;
    std::string installer_url;
    std::string installer_sha256;
    std::vector<std::string> changelog;
};

struct QueueConfig {
    std::string name = "Main Queue";
    int max_concurrent = 3;
    std::string start_time; // HH:MM optional
    std::string end_time;   // HH:MM optional
    std::string post_action = "none"; // none, beep, sleep, shutdown
};

struct EngineCallbacks {
    std::function<void(const Download&)> on_new;
    std::function<void(const Download&)> on_progress;
    std::function<void(const Download&)> on_complete;
    std::function<void(const Download&)> on_error;
    std::function<void(const Download&)> on_paused;
    std::function<void(const std::string& id, const std::string& status)> on_resumed;
    std::function<void(const Download&)> on_cancelled;
    std::function<void(uint64_t total_speed, size_t active_count, uint64_t speed_limit)> on_speed;
    std::function<void()> on_focus_requested;
};

class DownloadEngine {
public:
    explicit DownloadEngine(std::wstring data_dir);
    ~DownloadEngine();

    DownloadEngine(const DownloadEngine&) = delete;
    DownloadEngine& operator=(const DownloadEngine&) = delete;

    void set_callbacks(EngineCallbacks callbacks);
    void start_background_services();
    void stop_all_services();

    JsonValue get_settings();
    JsonValue update_settings(const JsonValue& updates, std::string* err = nullptr);

    std::vector<Download> get_downloads();
    std::optional<Download> get_download(const std::string& id);

    std::optional<Download> add_download(
        const std::string& url,
        const std::optional<std::string>& filename,
        const std::optional<std::string>& save_dir,
        const JsonValue& options,
        std::string& err_out);

    bool pause_download(const std::string& id, Download* updated_out = nullptr, std::string* err_out = nullptr);
    bool resume_download(const std::string& id, Download* updated_out = nullptr, std::string* err_out = nullptr);
    bool cancel_download(const std::string& id, Download* updated_out = nullptr, std::string* err_out = nullptr);
    bool delete_download(const std::string& id, std::string* err_out = nullptr);
    bool delete_download(const std::string& id, bool delete_file, std::string* err_out = nullptr);
    size_t clear_completed();

    void pause_all();
    void resume_all();
    void cancel_all();

    std::vector<QueueConfig> get_queues();
    bool save_queues(const std::vector<QueueConfig>& queues, std::string* err_out = nullptr);
    void start_queue(const std::string& queue_name);
    void stop_queue(const std::string& queue_name);
    bool move_to_queue(const std::string& id, const std::string& queue_name, std::string* err_out = nullptr);

    bool refresh_download_url(const std::string& id, const std::string& new_url,
                              std::string* err_out = nullptr, bool auto_resume = true);
    std::optional<Download> find_duplicate_download(const std::string& url,
                                                    const std::string& filename,
                                                    const std::string& save_dir);

    bool schedule_download(const std::string& id, const std::string& start_time_iso, std::string& err_out);
    bool set_speed_limit(uint64_t bytes_per_sec, std::string* err_out = nullptr);

    EngineStats get_stats();
    size_t active_download_count();
    uint64_t active_download_speed();
    std::vector<Download> sync_active_speeds();
    uint64_t current_speed_limit();

    bool export_downloads(const std::wstring& file_path, size_t& count_out, std::string& err_out);
    bool import_downloads(const std::wstring& file_path, size_t& count_out, std::string& err_out);
    bool export_url_list(const std::wstring& file_path, size_t& count_out, std::string& err_out);
    bool import_url_list(const std::wstring& file_path, bool start_immediate, size_t& count_out, std::string& err_out);
    bool download_extension_zip(std::wstring& saved_path_out, std::string& err_out);

    UpdateCheckResult check_for_updates();
    bool download_and_launch_update(
        const UpdateCheckResult& info,
        const std::atomic<uint8_t>* control,
        const std::function<void(uint64_t downloaded, uint64_t total)>& progress_cb,
        std::wstring& installer_path_out,
        std::string& err_out);
    bool launch_in_app_update_installer(const std::wstring& installer_path, std::string& err_out);
    void request_focus();

    // Helpers used by workers and media downloader
    std::optional<Download> mutate_download(const std::string& id, const std::function<void(Download&)>& fn, bool persist_now);
    bool persist_downloads();
    void register_speed_meter(const std::string& id, std::shared_ptr<SpeedMeter> meter);
    void unregister_speed_meter(const std::string& id);
    void notify_progress(const Download& d);
    void notify_speed();

private:
    std::wstring data_dir_;
    std::mutex state_mutex_;
    std::mutex persist_mutex_;
    std::mutex start_mutex_;
    std::mutex shutdown_mutex_;

    JsonValue settings_;
    std::vector<Download> downloads_;
    std::map<std::string, std::shared_ptr<std::atomic<uint8_t>>> controls_;
    std::map<std::string, std::shared_ptr<SpeedMeter>> speed_meters_;
    std::map<std::string, std::thread> tasks_;
    std::map<std::string, std::string> schedule_tokens_;
    std::vector<std::thread> detached_helpers_;
    std::mutex helpers_mutex_;

    std::atomic<uint64_t> speed_limit_{0};
    RateLimiter rate_limiter_;
    std::atomic<uint8_t> shutdown_triggered_{0};
    std::atomic<bool> stopping_{false};
    std::thread bandwidth_thread_;

    EngineCallbacks callbacks_;
    std::mutex cb_mutex_;

    bool persist_all();
    void stop_task(const std::string& id, uint8_t signal);
    void clear_schedule(const std::string& id);
    bool start_download(const std::string& id, std::string* err_out = nullptr);
    void start_next_queued();
    void restore_scheduled_downloads();
    void refresh_speed_limit();
    void cancel_pending_shutdown();
    void maybe_shutdown_after_complete();

    bool run_download(const std::string& id, const std::shared_ptr<std::atomic<uint8_t>>& control, std::string& err_out);
    void remove_download_partials(const Download& d);
    void track_helper(std::thread t);
    EngineCallbacks copy_callbacks();
};

std::string build_in_app_update_script(
    const std::string& installer_path_utf8,
    const std::string& install_dir_utf8,
    const std::string& relaunch_exe_utf8,
    bool has_uninstaller);
bool verify_pe_executable_file(const std::wstring& path, std::string& err_out);

} // namespace sdl::engine
