#pragma once

#include "engine/download_engine.hpp"
#include "engine/media_downloader.hpp"
#include "engine/url_tools.hpp"
#include "ui/mfc_win32.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace sdl::ui {

struct AddDownloadInput {
    std::string url;
    std::string save_dir;
    std::string filename; // empty if auto
    std::string description;
    uint64_t max_segments = 8;
    std::string sha256;
    bool scheduled = false;
    std::string schedule_iso_utc;
    std::string queue_name = "Main Queue";
    std::string auth_header;
    std::string media_format;
    bool embed_thumbnail = false;
    bool write_subtitles = false;
    std::vector<std::string> playlist_urls;
};

class CAddDownloadDialog : public CDialog {
public:
    CAddDownloadDialog(const JsonValue& settings, std::string prefill_url = "", bool start_scheduled = false);
    const AddDownloadInput& result_input() const { return out_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT OnNotify(NMHDR* nm) override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    JsonValue settings_;
    std::string prefill_url_;
    bool start_scheduled_ = false;
    bool filename_auto_ = true;
    bool updating_text_ = false;
    AddDownloadInput out_;

    HWND ed_url_ = nullptr;
    HWND ed_save_as_ = nullptr;
    HWND ed_filename_ = nullptr;
    HWND ed_desc_ = nullptr;
    HWND cmb_queue_ = nullptr;
    HWND ed_auth_ = nullptr;
    HWND lbl_media_ = nullptr;
    HWND slider_segs_ = nullptr;
    HWND lbl_segs_ = nullptr;
    HWND ed_sha_ = nullptr;
    HWND chk_sched_ = nullptr;
    HWND dt_date_ = nullptr;
    HWND dt_time_ = nullptr;

    void UpdateFromUrl();
    std::wstring DefaultSavePath(const std::string& filename) const;
    void ToggleScheduleControls(bool show);
    bool ValidateAndCommit();
};

class COptionsDialog : public CDialog {
public:
    explicit COptionsDialog(engine::DownloadEngine& engine);
    bool settings_saved() const { return saved_; }
    bool install_launched() const { return install_launched_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT OnNotify(NMHDR* nm) override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    engine::DownloadEngine& engine_;
    JsonValue settings_;
    bool saved_ = false;
    bool install_launched_ = false;

    CTabCtrl tabs_;
    std::vector<std::vector<HWND>> tab_pages_;

    // General
    HWND ed_dir_ = nullptr;
    HWND cmb_theme_ = nullptr;
    HWND chk_autostart_ = nullptr;
    HWND chk_min_tray_ = nullptr;
    HWND chk_close_tray_ = nullptr;
    HWND chk_notif_ = nullptr;
    HWND chk_clip_ = nullptr;
    HWND chk_cat_dirs_ = nullptr;

    // Downloads
    HWND ed_concurrent_ = nullptr;
    HWND spin_concurrent_ = nullptr;
    HWND slider_segs_ = nullptr;
    HWND lbl_segs_ = nullptr;
    HWND chk_shutdown_ = nullptr;
    HWND chk_virus_scan_ = nullptr;
    HWND chk_dup_ask_ = nullptr;
    HWND chk_prog_win_ = nullptr;
    HWND ed_post_cmd_ = nullptr;

    // Connection
    HWND ed_speed_limit_ = nullptr;
    HWND cmb_proxy_type_ = nullptr;
    HWND ed_proxy_host_ = nullptr;
    HWND ed_proxy_port_ = nullptr;
    HWND ed_proxy_user_ = nullptr;
    HWND ed_proxy_pass_ = nullptr;
    HWND ed_custom_ua_ = nullptr;

    // File Types
    CListCtrl lv_filetypes_;

    // Updates
    HWND chk_auto_update_ = nullptr;
    HWND ed_update_url_ = nullptr;
    HWND lbl_update_status_ = nullptr;
    HWND btn_check_now_ = nullptr;

    void SwitchTab(int idx);
    void SaveAll();
};

class CExtensionDialog : public CDialog {
public:
    explicit CExtensionDialog(engine::DownloadEngine& engine);

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    engine::DownloadEngine& engine_;
};

class CUpdateDialog : public CDialog {
public:
    explicit CUpdateDialog(const engine::UpdateCheckResult& info, engine::DownloadEngine* engine = nullptr);
    ~CUpdateDialog() override;
    bool install_launched() const { return install_launched_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    engine::UpdateCheckResult info_;
    engine::DownloadEngine* engine_ = nullptr;
    bool install_launched_ = false;
    HWND btn_dl_ = nullptr;
    HWND pb_prog_ = nullptr;
    HWND lbl_prog_ = nullptr;
    std::shared_ptr<std::atomic<bool>> alive_;
    std::shared_ptr<std::atomic<uint8_t>> cancel_flag_;
};

class CMediaFormatDialog : public CDialog {
public:
    explicit CMediaFormatDialog(std::string url);
    ~CMediaFormatDialog() override;

    std::string selected_format() const { return format_id_; }
    std::string selected_label() const { return format_label_; }
    bool embed_thumbnail() const { return embed_thumb_; }
    bool write_subtitles() const { return write_subs_; }
    const std::vector<std::string>& selected_playlist_urls() const { return playlist_urls_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    std::string url_;
    std::string format_id_ = "best";
    std::string format_label_ = "Best Quality Video (MP4)";
    bool embed_thumb_ = false;
    bool write_subs_ = false;
    std::vector<std::string> playlist_urls_;
    engine::MediaProbeResult probe_;
    std::shared_ptr<std::atomic<bool>> alive_;

    HWND lbl_title_ = nullptr;
    HWND cmb_format_ = nullptr;
    HWND chk_thumb_ = nullptr;
    HWND chk_subs_ = nullptr;
    HWND lbl_pl_ = nullptr;
    CListCtrl lv_playlist_;
};

class CQueuesDialog : public CDialog {
public:
    explicit CQueuesDialog(engine::DownloadEngine& engine);
    bool modified() const { return modified_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT OnNotify(NMHDR* nm) override;

private:
    engine::DownloadEngine& engine_;
    std::vector<engine::QueueConfig> queues_;
    bool modified_ = false;
    CListCtrl lv_queues_;
    HWND ed_name_ = nullptr;
    HWND ed_conc_ = nullptr;
    HWND ed_start_ = nullptr;
    HWND ed_end_ = nullptr;
    HWND cmb_post_ = nullptr;

    void RefreshList();
    void LoadSelection(int row);
};

class CDuplicateDialog : public CDialog {
public:
    enum class Choice { Cancel, Resume, Rename, Overwrite };
    CDuplicateDialog(std::wstring filename, bool can_resume);
    Choice choice() const { return choice_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    std::wstring filename_;
    bool can_resume_ = false;
    Choice choice_ = Choice::Cancel;
};

class CRefreshUrlDialog : public CDialog {
public:
    CRefreshUrlDialog(std::wstring filename, std::string old_url);
    const std::string& new_url() const { return new_url_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    std::wstring filename_;
    std::string old_url_;
    std::string new_url_;
    HWND ed_new_ = nullptr;
};

class CPropertiesDialog : public CDialog {
public:
    explicit CPropertiesDialog(const engine::Download& dl);

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    engine::Download dl_;
    HWND lbl_checksum_ = nullptr;
    CListCtrl lv_segments_;
};

class CBatchDownloadDialog : public CDialog {
public:
    explicit CBatchDownloadDialog(const JsonValue& settings);

    struct BatchResult {
        std::vector<std::string> urls;
        std::string save_dir;
        uint64_t max_segments = 8;
        bool start_immediate = true;
    };
    const BatchResult& result_input() const { return out_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    JsonValue settings_;
    BatchResult out_;
    HWND ed_urls_ = nullptr;
    HWND lbl_count_ = nullptr;
    HWND ed_dir_ = nullptr;
    HWND slider_segs_ = nullptr;
    HWND lbl_segs_ = nullptr;
    HWND chk_start_ = nullptr;

    void UpdatePreviewCount();
};

struct GrabbedItem {
    engine::GrabbedLink link;
    bool selected = true;
};

class CSiteGrabberDialog : public CDialog {
public:
    explicit CSiteGrabberDialog(const JsonValue& settings);
    ~CSiteGrabberDialog() override;

    struct GrabSelection {
        std::vector<std::string> urls;
        std::string save_dir;
        bool start_immediate = true;
    };
    const GrabSelection& result_input() const { return out_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    JsonValue settings_;
    GrabSelection out_;
    HWND ed_url_ = nullptr;
    HWND btn_scan_ = nullptr;
    HWND cmb_filter_ = nullptr;
    HWND lbl_status_ = nullptr;
    HWND ed_dir_ = nullptr;
    HWND chk_start_ = nullptr;
    CListCtrl lv_links_;

    std::vector<GrabbedItem> all_links_;
    std::vector<size_t> visible_indices_;
    std::shared_ptr<std::atomic<bool>> alive_;

    void SyncVisibleSelections();
    void StartScan();
    void ApplyFilter();
};

class CBandwidthScheduleDialog : public CDialog {
public:
    explicit CBandwidthScheduleDialog(engine::DownloadEngine& engine);
    bool saved() const { return saved_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    engine::DownloadEngine& engine_;
    bool saved_ = false;
    HWND chk_enable_ = nullptr;
    HWND ed_start_ = nullptr;
    HWND ed_end_ = nullptr;
    HWND ed_kbps_ = nullptr;
    HWND chk_days_[7]{};
};

class CVerifyHashDialog : public CDialog {
public:
    explicit CVerifyHashDialog(std::wstring initial_path = L"");

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    std::wstring initial_path_;
    HWND ed_file_ = nullptr;
    HWND ed_expected_ = nullptr;
    HWND ed_computed_ = nullptr;
    HWND lbl_result_ = nullptr;
};

class CConfirmDeleteDialog : public CDialog {
public:
    CConfirmDeleteDialog(std::wstring prompt, bool allow_delete_file);
    bool delete_files() const { return delete_files_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    std::wstring prompt_;
    bool allow_delete_file_ = false;
    bool delete_files_ = false;
    HWND chk_delete_file_ = nullptr;
};

class CSpeedLimitDialog : public CDialog {
public:
    explicit CSpeedLimitDialog(uint64_t current_bytes_per_sec);
    uint64_t speed_bytes_per_sec() const { return result_bps_; }

protected:
    void OnInitDialog() override;
    bool OnCommand(WORD id, WORD code, HWND src) override;

private:
    uint64_t current_bps_ = 0;
    uint64_t result_bps_ = 0;
    HWND ed_kbps_ = nullptr;
};

class CAboutDialog : public CDialog {
protected:
    void OnInitDialog() override;
};

} // namespace sdl::ui
