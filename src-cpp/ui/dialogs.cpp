#define NOMINMAX
#include "ui/dialogs.hpp"
#include "core/utf8.hpp"
#include "engine/download_types.hpp"
#include "engine/http_socket.hpp"
#include "engine/sha256.hpp"
#include "ui/theme.hpp"
#include "win32/win32_clipboard.hpp"
#include "win32/win32_file.hpp"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>

namespace sdl::ui {

namespace {
constexpr int IDC_ADD_URL = 1001;
constexpr int IDC_ADD_PASTE = 1002;
constexpr int IDC_ADD_SAVEAS = 1003;
constexpr int IDC_ADD_BROWSE = 1004;
constexpr int IDC_ADD_FILENAME = 1005;
constexpr int IDC_ADD_DESC = 1006;
constexpr int IDC_ADD_SEGMENTS = 1007;
constexpr int IDC_ADD_SEG_VAL = 1008;
constexpr int IDC_ADD_SHA = 1009;
constexpr int IDC_ADD_CHK_SCHED = 1010;
constexpr int IDC_ADD_DATE = 1011;
constexpr int IDC_ADD_TIME = 1012;
constexpr int IDC_ADD_QUEUE = 1013;
constexpr int IDC_ADD_AUTH = 1014;
constexpr int IDC_ADD_MEDIA = 1015;
constexpr int IDC_ADD_MEDIA_LBL = 1016;

constexpr int IDC_OPT_TABS = 2001;
constexpr int IDC_OPT_DIR = 2002;
constexpr int IDC_OPT_BROWSE_DIR = 2003;
constexpr int IDC_OPT_AUTOSTART = 2004;
constexpr int IDC_OPT_MIN_TRAY = 2005;
constexpr int IDC_OPT_CLOSE_TRAY = 2006;
constexpr int IDC_OPT_NOTIF = 2007;
constexpr int IDC_OPT_CLIP = 2008;
constexpr int IDC_OPT_CAT_DIRS = 2009;
constexpr int IDC_OPT_THEME = 2023;
constexpr int IDC_OPT_CONCURRENT = 2010;
constexpr int IDC_OPT_CONCURRENT_SPIN = 2011;
constexpr int IDC_OPT_SEGS = 2012;
constexpr int IDC_OPT_SEGS_VAL = 2013;
constexpr int IDC_OPT_SHUTDOWN = 2014;
constexpr int IDC_OPT_VIRUS = 2024;
constexpr int IDC_OPT_DUP_ASK = 2025;
constexpr int IDC_OPT_PROG_WIN = 2026;
constexpr int IDC_OPT_POST_CMD = 2027;
constexpr int IDC_OPT_SPEED_LIMIT = 2015;
constexpr int IDC_OPT_PROXY_TYPE = 2028;
constexpr int IDC_OPT_PROXY_HOST = 2029;
constexpr int IDC_OPT_PROXY_PORT = 2030;
constexpr int IDC_OPT_PROXY_USER = 2031;
constexpr int IDC_OPT_PROXY_PASS = 2032;
constexpr int IDC_OPT_CUSTOM_UA = 2033;
constexpr int IDC_OPT_FILETYPES = 2016;
constexpr int IDC_OPT_AUTO_UPDATE = 2017;
constexpr int IDC_OPT_UPDATE_URL = 2018;
constexpr int IDC_OPT_CHECK_NOW = 2019;
constexpr int IDC_OPT_UPDATE_STATUS = 2020;
constexpr int IDC_OPT_EXPORT = 2021;
constexpr int IDC_OPT_IMPORT = 2022;

constexpr int IDC_EXT_DOWNLOAD = 3001;
constexpr int IDC_EXT_OPEN_DIR = 3002;
constexpr int IDC_UPD_DOWNLOAD = 3101;
constexpr int IDC_UPD_PROGRESS = 3102;
constexpr int IDC_UPD_STATUS = 3103;
constexpr UINT WM_APP_UPD_PROGRESS = WM_APP + 57;
constexpr UINT WM_APP_UPD_DONE = WM_APP + 58;

constexpr int IDC_MEDIA_TITLE = 3901;
constexpr int IDC_MEDIA_FORMAT = 3902;
constexpr int IDC_MEDIA_THUMB = 3903;
constexpr int IDC_MEDIA_SUBS = 3904;
constexpr int IDC_MEDIA_PL_LBL = 3905;
constexpr int IDC_MEDIA_PL_LIST = 3906;
constexpr UINT WM_APP_MEDIA_PROBED = WM_APP + 59;

constexpr int IDC_Q_LIST = 3921;
constexpr int IDC_Q_NAME = 3922;
constexpr int IDC_Q_CONC = 3923;
constexpr int IDC_Q_START = 3924;
constexpr int IDC_Q_END = 3925;
constexpr int IDC_Q_POST = 3926;
constexpr int IDC_Q_ADD_UPD = 3927;
constexpr int IDC_Q_DEL = 3928;
constexpr int IDC_Q_RUN = 3929;
constexpr int IDC_Q_STOP = 3930;

constexpr int IDC_DUP_RESUME = 3941;
constexpr int IDC_DUP_RENAME = 3942;
constexpr int IDC_DUP_OVERWRITE = 3943;

constexpr int IDC_REF_NEW = 3951;
constexpr int IDC_REF_PASTE = 3952;
constexpr int IDC_PROP_VERIFY = 3201;
constexpr int IDC_PROP_CHECKSUM_VAL = 3202;
constexpr int IDC_PROP_SEGS = 3203;
constexpr int IDC_PROP_OPEN_FILE = 3204;
constexpr int IDC_PROP_OPEN_FOLDER = 3205;
constexpr int IDC_PROP_COPY_URL = 3206;

constexpr int IDC_BATCH_URLS = 3301;
constexpr int IDC_BATCH_PASTE = 3302;
constexpr int IDC_BATCH_COUNT = 3303;
constexpr int IDC_BATCH_DIR = 3304;
constexpr int IDC_BATCH_BROWSE = 3305;
constexpr int IDC_BATCH_SEGS = 3306;
constexpr int IDC_BATCH_SEG_VAL = 3307;
constexpr int IDC_BATCH_START = 3308;

constexpr int IDC_GRAB_URL = 3401;
constexpr int IDC_GRAB_SCAN = 3402;
constexpr int IDC_GRAB_FILTER = 3403;
constexpr int IDC_GRAB_SEL_ALL = 3404;
constexpr int IDC_GRAB_SEL_NONE = 3405;
constexpr int IDC_GRAB_STATUS = 3406;
constexpr int IDC_GRAB_LIST = 3407;
constexpr int IDC_GRAB_DIR = 3408;
constexpr int IDC_GRAB_BROWSE = 3409;
constexpr int IDC_GRAB_START = 3410;
constexpr UINT WM_APP_GRAB_DONE = WM_APP + 55;

constexpr int IDC_SCHED_ENABLE = 3501;
constexpr int IDC_SCHED_START = 3502;
constexpr int IDC_SCHED_END = 3503;
constexpr int IDC_SCHED_KBPS = 3504;
constexpr int IDC_SCHED_DAY_BASE = 3510;

constexpr int IDC_HASH_FILE = 3601;
constexpr int IDC_HASH_BROWSE = 3602;
constexpr int IDC_HASH_EXPECTED = 3603;
constexpr int IDC_HASH_COMPUTED = 3604;
constexpr int IDC_HASH_STATUS = 3605;
constexpr int IDC_HASH_COMPUTE = 3606;

constexpr int IDC_DEL_CHK_FILE = 3701;
constexpr int IDC_SPD_KBPS = 3801;
} // namespace

// ── CAddDownloadDialog ────────────────────────────────────────────────────────

CAddDownloadDialog::CAddDownloadDialog(const JsonValue& settings, std::string prefill_url, bool start_scheduled)
    : settings_(settings), prefill_url_(std::move(prefill_url)), start_scheduled_(start_scheduled) {}

void CAddDownloadDialog::OnInitDialog() {
    int y = 14;
    CreateLabel(L"URL:", 14, y + 3, 76, 18);
    ed_url_ = CreateEdit(utf8_to_wide(prefill_url_), 96, y, 310, 22, IDC_ADD_URL);
    CreateButton(L"Paste", 412, y, 64, 22, IDC_ADD_PASTE);

    y += 30;
    CreateLabel(L"Save As:", 14, y + 3, 76, 18);
    ed_save_as_ = CreateEdit(DefaultSavePath(""), 96, y, 310, 22, IDC_ADD_SAVEAS);
    CreateButton(L"Browse...", 412, y, 64, 22, IDC_ADD_BROWSE);

    y += 30;
    CreateLabel(L"File name:", 14, y + 3, 76, 18);
    ed_filename_ = CreateEdit(L"", 96, y, 380, 22, IDC_ADD_FILENAME);
    ::SendMessageW(ed_filename_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Detected from URL"));

    y += 30;
    CreateLabel(L"Description:", 14, y + 3, 76, 18);
    ed_desc_ = CreateEdit(L"", 96, y, 380, 22, IDC_ADD_DESC);
    ::SendMessageW(ed_desc_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Optional note"));

    y += 32;
    CreateLabel(L"Connections:", 14, y + 3, 76, 18);
    slider_segs_ = CreateWindowExW(
        0, TRACKBAR_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        ScaleDpi(96, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(330, hwnd_), ScaleDpi(26, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_ADD_SEGMENTS)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(slider_segs_, TBM_SETRANGE, TRUE, MAKELPARAM(1, 32));
    ::SendMessageW(slider_segs_, TBM_SETTICFREQ, 4, 0);
    int def_segs = static_cast<int>(std::clamp<uint64_t>(settings_.get("maxSegments").as_uint64(8), 1, 32));
    ::SendMessageW(slider_segs_, TBM_SETPOS, TRUE, def_segs);
    lbl_segs_ = CreateLabel(std::to_wstring(def_segs), 434, y + 4, 42, 18, IDC_ADD_SEG_VAL);

    y += 32;
    CreateLabel(L"SHA-256:", 14, y + 3, 76, 18);
    ed_sha_ = CreateEdit(L"", 96, y, 380, 22, IDC_ADD_SHA);
    ::SendMessageW(ed_sha_, EM_LIMITTEXT, 64, 0);
    ::SendMessageW(ed_sha_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Optional checksum (64 hex characters)"));

    y += 30;
    CreateLabel(L"Queue:", 14, y + 3, 76, 18);
    cmb_queue_ = CreateWindowExW(
        0, WC_COMBOBOXW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        ScaleDpi(96, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(156, hwnd_), ScaleDpi(150, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_ADD_QUEUE)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(cmb_queue_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    const auto& q_arr = settings_.get("queues");
    int q_count = 0;
    if (q_arr.is_array()) {
        for (const auto& q : q_arr.as_array()) {
            std::wstring qn = utf8_to_wide(q.get("name").as_string());
            if (!qn.empty()) {
                ::SendMessageW(cmb_queue_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(qn.c_str()));
                ++q_count;
            }
        }
    }
    if (q_count == 0) {
        ::SendMessageW(cmb_queue_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Main Queue"));
    }
    ::SendMessageW(cmb_queue_, CB_SETCURSEL, 0, 0);

    CreateButton(L"Format / Playlist...", 260, y - 1, 122, 23, IDC_ADD_MEDIA);
    lbl_media_ = CreateLabel(L"Default", 388, y + 3, 94, 18, IDC_ADD_MEDIA_LBL);

    y += 30;
    CreateLabel(L"Auth header:", 14, y + 3, 76, 18);
    ed_auth_ = CreateEdit(L"", 96, y, 380, 22, IDC_ADD_AUTH);
    ::SendMessageW(ed_auth_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Optional Authorization (Basic / Bearer ...)"));

    y += 30;
    chk_sched_ = CreateCheckBox(L"Start download later", 96, y, 180, 20, IDC_ADD_CHK_SCHED, start_scheduled_);

    y += 26;
    CreateLabel(L"Start at:", 14, y + 3, 76, 18);
    dt_date_ = CreateWindowExW(
        0, DATETIMEPICK_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | DTS_SHORTDATEFORMAT,
        ScaleDpi(96, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(120, hwnd_), ScaleDpi(22, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_ADD_DATE)),
        GetModuleHandleW(nullptr), nullptr);
    dt_time_ = CreateWindowExW(
        0, DATETIMEPICK_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | DTS_TIMEFORMAT,
        ScaleDpi(224, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(110, hwnd_), ScaleDpi(22, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_ADD_TIME)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(dt_date_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    ::SendMessageW(dt_time_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    // Default schedule +1 hour
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER ui{};
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    ui.QuadPart += 3600ULL * 10000000ULL;
    ft.dwLowDateTime = ui.LowPart;
    ft.dwHighDateTime = ui.HighPart;
    SYSTEMTIME utc{}, local{};
    FileTimeToSystemTime(&ft, &utc);
    SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local);
    ::SendMessageW(dt_date_, DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>(&local));
    ::SendMessageW(dt_time_, DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>(&local));

    ToggleScheduleControls(start_scheduled_);

    CreateButton(L"Start Download", 280, 336, 108, 26, IDOK, true);
    CreateButton(L"Cancel", 396, 336, 80, 26, IDCANCEL, false);

    if (!prefill_url_.empty()) {
        UpdateFromUrl();
        ::SendMessageW(ed_url_, EM_SETSEL, 0, -1);
    }
    SetFocus(ed_url_);
}

std::wstring CAddDownloadDialog::DefaultSavePath(const std::string& filename) const {
    std::string cfg_dir = settings_.get("downloadDir").as_string();
    std::wstring base = cfg_dir.empty() ? win32::get_default_downloads_dir() : utf8_to_wide(cfg_dir);
    if (filename.empty()) return base + L"\\";
    if (settings_.get("organizeByCategory").as_bool(true)) {
        std::string cat = engine::category_for(filename);
        if (auto sub = engine::category_subfolder(settings_, cat)) {
            base = win32::join_path(base, utf8_to_wide(*sub));
        }
    }
    return win32::join_path(base, utf8_to_wide(filename));
}

void CAddDownloadDialog::UpdateFromUrl() {
    if (!filename_auto_) return;
    wchar_t buf[4096]{};
    ::GetWindowTextW(ed_url_, buf, 4096);
    std::string url = trim_ascii(wide_to_utf8(buf));
    if (url.empty()) return;
    if (!engine::parse_url(url)) return;
    std::string name = engine::url_filename_from_url(url);
    if (!name.empty() && name != "download") {
        updating_text_ = true;
        ::SetWindowTextW(ed_filename_, utf8_to_wide(name).c_str());
        ::SetWindowTextW(ed_save_as_, DefaultSavePath(name).c_str());
        updating_text_ = false;
    }
}

void CAddDownloadDialog::ToggleScheduleControls(bool show) {
    ::EnableWindow(dt_date_, show ? TRUE : FALSE);
    ::EnableWindow(dt_time_, show ? TRUE : FALSE);
}

bool CAddDownloadDialog::ValidateAndCommit() {
    wchar_t buf[4096]{};
    ::GetWindowTextW(ed_url_, buf, 4096);
    std::string url = trim_ascii(wide_to_utf8(buf));
    if (url.empty() || !engine::parse_url(url)) {
        MessageBoxW(hwnd_, L"Please enter a valid HTTP or HTTPS URL.", L"Syntax Downloader", MB_ICONWARNING | MB_OK);
        SetFocus(ed_url_);
        return false;
    }

    wchar_t path_buf[MAX_PATH * 2]{};
    ::GetWindowTextW(ed_save_as_, path_buf, MAX_PATH * 2);
    std::wstring save_path = path_buf;
    std::wstring dir = win32::dirname_wide(save_path);
    std::wstring path_fn = win32::filename_wide(save_path);
    if (dir.empty()) {
        std::string cfg = settings_.get("downloadDir").as_string();
        dir = cfg.empty() ? win32::get_default_downloads_dir() : utf8_to_wide(cfg);
    }

    wchar_t fn_buf[512]{};
    ::GetWindowTextW(ed_filename_, fn_buf, 512);
    std::string typed_fn = trim_ascii(wide_to_utf8(!path_fn.empty() ? path_fn : std::wstring(fn_buf)));
    if (!filename_auto_ && typed_fn.empty()) {
        MessageBoxW(hwnd_, L"Please enter a file name.", L"Syntax Downloader", MB_ICONWARNING | MB_OK);
        SetFocus(ed_filename_);
        return false;
    }

    wchar_t sha_buf[128]{};
    ::GetWindowTextW(ed_sha_, sha_buf, 128);
    std::string sha_err;
    auto sha_norm = engine::normalize_sha256(wide_to_utf8(sha_buf), &sha_err);
    if (!sha_norm) {
        MessageBoxW(hwnd_, utf8_to_wide(sha_err).c_str(), L"Syntax Downloader", MB_ICONWARNING | MB_OK);
        SetFocus(ed_sha_);
        return false;
    }

    bool sched = (::SendMessageW(chk_sched_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    std::string sched_iso;
    if (sched) {
        SYSTEMTIME d_st{}, t_st{}, local_st{}, utc_st{};
        ::SendMessageW(dt_date_, DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&d_st));
        ::SendMessageW(dt_time_, DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>(&t_st));
        local_st.wYear = d_st.wYear;
        local_st.wMonth = d_st.wMonth;
        local_st.wDay = d_st.wDay;
        local_st.wHour = t_st.wHour;
        local_st.wMinute = t_st.wMinute;
        local_st.wSecond = t_st.wSecond;

        FILETIME local_ft{}, utc_ft{}, now_ft{};
        SystemTimeToFileTime(&local_st, &local_ft);
        TzSpecificLocalTimeToSystemTime(nullptr, &local_st, &utc_st);
        SystemTimeToFileTime(&utc_st, &utc_ft);
        GetSystemTimeAsFileTime(&now_ft);

        ULARGE_INTEGER target_ui{utc_ft.dwLowDateTime, utc_ft.dwHighDateTime};
        ULARGE_INTEGER now_ui{now_ft.dwLowDateTime, now_ft.dwHighDateTime};
        if (target_ui.QuadPart <= now_ui.QuadPart) {
            MessageBoxW(hwnd_, L"The scheduled start time must be in the future.", L"Syntax Downloader", MB_ICONWARNING | MB_OK);
            return false;
        }
        char iso[32];
        std::snprintf(iso, sizeof(iso), "%04u-%02u-%02uT%02u:%02u:%02uZ",
                      utc_st.wYear, utc_st.wMonth, utc_st.wDay,
                      utc_st.wHour, utc_st.wMinute, utc_st.wSecond);
        sched_iso = iso;
    }

    wchar_t desc_buf[1024]{};
    ::GetWindowTextW(ed_desc_, desc_buf, 1024);

    wchar_t q_buf[128]{};
    ::GetWindowTextW(cmb_queue_, q_buf, 128);
    wchar_t auth_buf[512]{};
    ::GetWindowTextW(ed_auth_, auth_buf, 512);

    out_.url = url;
    out_.save_dir = wide_to_utf8(dir);
    out_.filename = filename_auto_ ? "" : typed_fn;
    out_.description = trim_ascii(wide_to_utf8(desc_buf));
    out_.max_segments = static_cast<uint64_t>(::SendMessageW(slider_segs_, TBM_GETPOS, 0, 0));
    out_.sha256 = *sha_norm;
    out_.scheduled = sched;
    out_.schedule_iso_utc = sched_iso;
    out_.queue_name = trim_ascii(wide_to_utf8(q_buf));
    if (out_.queue_name.empty()) out_.queue_name = "Main Queue";
    out_.auth_header = trim_ascii(wide_to_utf8(auth_buf));
    return true;
}

bool CAddDownloadDialog::OnCommand(WORD id, WORD code, HWND) {
    if (id == IDC_ADD_MEDIA && code == BN_CLICKED) {
        wchar_t url_buf[4096]{};
        ::GetWindowTextW(ed_url_, url_buf, 4096);
        std::string u = trim_ascii(wide_to_utf8(url_buf));
        if (!engine::parse_url(u)) {
            MessageBoxW(hwnd_, L"Enter an HTTP/HTTPS URL first to inspect formats or playlists.", L"Media Options", MB_ICONWARNING | MB_OK);
            return true;
        }
        CMediaFormatDialog dlg(u);
        if (dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Media Format & Playlist", 520, 410) == IDOK) {
            out_.media_format = dlg.selected_format();
            out_.embed_thumbnail = dlg.embed_thumbnail();
            out_.write_subtitles = dlg.write_subtitles();
            out_.playlist_urls = dlg.selected_playlist_urls();
            ::SetWindowTextW(lbl_media_, utf8_to_wide(dlg.selected_format()).c_str());
        }
        return true;
    }
    if (id == IDC_ADD_PASTE && code == BN_CLICKED) {
        if (auto txt = win32::get_clipboard_text(hwnd_)) {
            ::SetWindowTextW(ed_url_, utf8_to_wide(trim_ascii(*txt)).c_str());
            UpdateFromUrl();
        }
        return true;
    }
    if (id == IDC_ADD_BROWSE && code == BN_CLICKED) {
        wchar_t cur[MAX_PATH * 2]{};
        ::GetWindowTextW(ed_save_as_, cur, MAX_PATH * 2);
        std::wstring chosen = BrowseForSaveFileDialog(hwnd_, L"Save As", cur);
        if (!chosen.empty()) {
            updating_text_ = true;
            ::SetWindowTextW(ed_save_as_, chosen.c_str());
            std::wstring base = win32::filename_wide(chosen);
            if (!base.empty()) ::SetWindowTextW(ed_filename_, base.c_str());
            updating_text_ = false;
            filename_auto_ = false;
        }
        return true;
    }
    if (id == IDC_ADD_CHK_SCHED && code == BN_CLICKED) {
        ToggleScheduleControls(::SendMessageW(chk_sched_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        return true;
    }
    if (id == IDC_ADD_URL && code == EN_CHANGE && !updating_text_) {
        UpdateFromUrl();
        return true;
    }
    if (id == IDC_ADD_FILENAME && code == EN_CHANGE && !updating_text_) {
        filename_auto_ = false;
        wchar_t fn_buf[512]{};
        ::GetWindowTextW(ed_filename_, fn_buf, 512);
        std::string fn = trim_ascii(wide_to_utf8(fn_buf));
        if (!fn.empty()) {
            updating_text_ = true;
            ::SetWindowTextW(ed_save_as_, DefaultSavePath(fn).c_str());
            updating_text_ = false;
        }
        return true;
    }
    if (id == IDC_ADD_SAVEAS && code == EN_CHANGE && !updating_text_) {
        filename_auto_ = false;
        wchar_t p_buf[MAX_PATH * 2]{};
        ::GetWindowTextW(ed_save_as_, p_buf, MAX_PATH * 2);
        std::wstring base = win32::filename_wide(p_buf);
        if (!base.empty()) {
            updating_text_ = true;
            ::SetWindowTextW(ed_filename_, base.c_str());
            updating_text_ = false;
        }
        return true;
    }
    if (id == IDOK) {
        if (ValidateAndCommit()) EndDialog(IDOK);
        return true;
    }
    return false;
}

LRESULT CAddDownloadDialog::OnNotify(NMHDR*) {
    return 0;
}

LRESULT CAddDownloadDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_HSCROLL && reinterpret_cast<HWND>(lp) == slider_segs_) {
        LRESULT pos = ::SendMessageW(slider_segs_, TBM_GETPOS, 0, 0);
        ::SetWindowTextW(lbl_segs_, std::to_wstring(pos).c_str());
        return 0;
    }
    return CDialog::WndProc(msg, wp, lp);
}

// ── COptionsDialog ────────────────────────────────────────────────────────────

COptionsDialog::COptionsDialog(engine::DownloadEngine& engine)
    : engine_(engine), settings_(engine.get_settings()) {}

void COptionsDialog::OnInitDialog() {
    tabs_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_OPT_TABS,
                 ScaleDpi(12, hwnd_), ScaleDpi(10, hwnd_), ScaleDpi(496, hwnd_), ScaleDpi(336, hwnd_));
    tabs_.SetFont(font_);
    tabs_.AddTab(0, L"General");
    tabs_.AddTab(1, L"Downloads");
    tabs_.AddTab(2, L"Connection");
    tabs_.AddTab(3, L"File Types");
    tabs_.AddTab(4, L"Updates");

    tab_pages_.resize(5);

    // Tab 0: General
    tab_pages_[0].push_back(CreateGroupBox(L"Download folder", 24, 44, 472, 66));
    tab_pages_[0].push_back(CreateLabel(L"Default folder:", 36, 68, 90, 18));
    ed_dir_ = CreateEdit(utf8_to_wide(settings_.get("downloadDir").as_string()), 130, 65, 282, 22, IDC_OPT_DIR, ES_READONLY);
    tab_pages_[0].push_back(ed_dir_);
    HWND b_dir = CreateButton(L"Browse...", 418, 65, 68, 22, IDC_OPT_BROWSE_DIR);
    tab_pages_[0].push_back(b_dir);

    tab_pages_[0].push_back(CreateGroupBox(L"Startup, behavior and appearance", 24, 114, 472, 184));
    chk_autostart_ = CreateCheckBox(L"Launch Syntax Downloader when Windows starts", 36, 134, 440, 20, IDC_OPT_AUTOSTART, settings_.get("startWithWindows").as_bool(false));
    chk_min_tray_ = CreateCheckBox(L"Start minimized to the system tray", 36, 156, 440, 20, IDC_OPT_MIN_TRAY, settings_.get("startMinimized").as_bool(false));
    chk_close_tray_ = CreateCheckBox(L"Minimize to tray when the window is closed", 36, 178, 440, 20, IDC_OPT_CLOSE_TRAY, settings_.get("closeToTray").as_bool(true));
    chk_notif_ = CreateCheckBox(L"Show download notifications", 36, 200, 440, 20, IDC_OPT_NOTIF, settings_.get("notifications").as_bool(true));
    chk_clip_ = CreateCheckBox(L"Monitor the clipboard for download links", 36, 222, 440, 20, IDC_OPT_CLIP, settings_.get("clipboardMonitoring").as_bool(true));
    chk_cat_dirs_ = CreateCheckBox(L"Save files into category subfolders (Compressed, Videos, Music, ...)", 36, 244, 440, 20, IDC_OPT_CAT_DIRS, settings_.get("organizeByCategory").as_bool(true));
    HWND lbl_thm = CreateLabel(L"Color theme:", 36, 270, 90, 18);
    cmb_theme_ = CreateWindowExW(
        0, WC_COMBOBOXW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        ScaleDpi(130, hwnd_), ScaleDpi(266, hwnd_), ScaleDpi(210, hwnd_), ScaleDpi(140, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_OPT_THEME)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(cmb_theme_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    std::string cur_theme = to_lower_ascii(settings_.get("theme").as_string("light"));
    int cur_theme_idx = 0;
    const auto& themes = all_themes();
    for (size_t i = 0; i < themes.size(); ++i) {
        ::SendMessageW(cmb_theme_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(themes[i].display_name.c_str()));
        if (themes[i].id == cur_theme) cur_theme_idx = static_cast<int>(i);
    }
    ::SendMessageW(cmb_theme_, CB_SETCURSEL, cur_theme_idx, 0);
    for (HWND h : {chk_autostart_, chk_min_tray_, chk_close_tray_, chk_notif_, chk_clip_, chk_cat_dirs_, lbl_thm, cmb_theme_}) {
        tab_pages_[0].push_back(h);
    }

    // Tab 1: Downloads
    tab_pages_[1].push_back(CreateGroupBox(L"Queue", 24, 44, 472, 66));
    tab_pages_[1].push_back(CreateLabel(L"Concurrent downloads:", 36, 68, 140, 18));
    int max_conc = static_cast<int>(std::clamp<int64_t>(settings_.get("maxConcurrent").as_int(3), 1, 10));
    ed_concurrent_ = CreateEdit(std::to_wstring(max_conc), 182, 65, 64, 22, IDC_OPT_CONCURRENT, ES_NUMBER);
    spin_concurrent_ = CreateWindowExW(
        0, UPDOWN_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_OPT_CONCURRENT_SPIN)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(spin_concurrent_, UDM_SETBUDDY, reinterpret_cast<WPARAM>(ed_concurrent_), 0);
    ::SendMessageW(spin_concurrent_, UDM_SETRANGE32, 1, 10);
    ::SendMessageW(spin_concurrent_, UDM_SETPOS32, 0, max_conc);
    tab_pages_[1].push_back(ed_concurrent_);
    tab_pages_[1].push_back(spin_concurrent_);

    tab_pages_[1].push_back(CreateGroupBox(L"Connections", 24, 118, 472, 76));
    tab_pages_[1].push_back(CreateLabel(L"Default segments:", 36, 146, 120, 18));
    slider_segs_ = CreateWindowExW(
        0, TRACKBAR_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
        ScaleDpi(160, hwnd_), ScaleDpi(142, hwnd_), ScaleDpi(270, hwnd_), ScaleDpi(26, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_OPT_SEGS)),
        GetModuleHandleW(nullptr), nullptr);
    int def_segs = static_cast<int>(std::clamp<uint64_t>(settings_.get("maxSegments").as_uint64(8), 1, 32));
    ::SendMessageW(slider_segs_, TBM_SETRANGE, TRUE, MAKELPARAM(1, 32));
    ::SendMessageW(slider_segs_, TBM_SETTICFREQ, 4, 0);
    ::SendMessageW(slider_segs_, TBM_SETPOS, TRUE, def_segs);
    lbl_segs_ = CreateLabel(std::to_wstring(def_segs), 438, 146, 40, 18, IDC_OPT_SEGS_VAL);
    tab_pages_[1].push_back(slider_segs_);
    tab_pages_[1].push_back(lbl_segs_);

    tab_pages_[1].push_back(CreateGroupBox(L"Automation and behavior", 24, 198, 472, 138));
    chk_shutdown_ = CreateCheckBox(L"Shut down Windows when all downloads finish", 36, 218, 440, 20, IDC_OPT_SHUTDOWN, settings_.get("shutdownAfterComplete").as_bool(false));
    chk_virus_scan_ = CreateCheckBox(L"Scan completed downloads with Windows Defender", 36, 240, 440, 20, IDC_OPT_VIRUS, settings_.get("autoVirusScan").as_bool(false));
    chk_dup_ask_ = CreateCheckBox(L"Prompt when duplicate download is detected", 36, 262, 440, 20, IDC_OPT_DUP_ASK, settings_.get("duplicateAction").as_string("ask") == "ask");
    chk_prog_win_ = CreateCheckBox(L"Open IDM-style progress window on download start", 36, 284, 440, 20, IDC_OPT_PROG_WIN, settings_.get("showProgressWindow").as_bool(false));
    HWND lbl_post = CreateLabel(L"Post command:", 36, 310, 96, 18);
    ed_post_cmd_ = CreateEdit(utf8_to_wide(settings_.get("postDownloadCommand").as_string()), 136, 307, 348, 22, IDC_OPT_POST_CMD);
    ::SendMessageW(ed_post_cmd_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Optional cmd hook using {file} {dir} {url}"));
    for (HWND h : {chk_shutdown_, chk_virus_scan_, chk_dup_ask_, chk_prog_win_, lbl_post, ed_post_cmd_}) {
        tab_pages_[1].push_back(h);
    }

    // Tab 2: Connection
    tab_pages_[2].push_back(CreateGroupBox(L"Speed limit", 24, 44, 472, 62));
    tab_pages_[2].push_back(CreateLabel(L"Limit (KB/s, 0 = unlimited):", 36, 68, 165, 18));
    uint64_t limit_kb = settings_.get("speedLimit").as_uint64(0) / 1024ULL;
    ed_speed_limit_ = CreateEdit(std::to_wstring(limit_kb), 208, 65, 100, 22, IDC_OPT_SPEED_LIMIT, ES_NUMBER);
    tab_pages_[2].push_back(ed_speed_limit_);

    tab_pages_[2].push_back(CreateGroupBox(L"Proxy & User-Agent", 24, 114, 472, 148));
    tab_pages_[2].push_back(CreateLabel(L"Proxy type:", 36, 138, 84, 18));
    cmb_proxy_type_ = CreateWindowExW(
        0, WC_COMBOBOXW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        ScaleDpi(124, hwnd_), ScaleDpi(135, hwnd_), ScaleDpi(110, hwnd_), ScaleDpi(100, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_OPT_PROXY_TYPE)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(cmb_proxy_type_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    ::SendMessageW(cmb_proxy_type_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"None"));
    ::SendMessageW(cmb_proxy_type_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"HTTP"));
    ::SendMessageW(cmb_proxy_type_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"SOCKS5"));
    std::string ptype = to_lower_ascii(settings_.get("proxyType").as_string("none"));
    ::SendMessageW(cmb_proxy_type_, CB_SETCURSEL, ptype == "http" ? 1 : (ptype == "socks5" ? 2 : 0), 0);

    tab_pages_[2].push_back(CreateLabel(L"Host:", 244, 138, 36, 18));
    ed_proxy_host_ = CreateEdit(utf8_to_wide(settings_.get("proxyHost").as_string()), 284, 135, 120, 22, IDC_OPT_PROXY_HOST);
    tab_pages_[2].push_back(CreateLabel(L"Port:", 410, 138, 32, 18));
    int pport = static_cast<int>(settings_.get("proxyPort").as_int(0));
    ed_proxy_port_ = CreateEdit(pport > 0 ? std::to_wstring(pport) : L"", 444, 135, 44, 22, IDC_OPT_PROXY_PORT, ES_NUMBER);

    tab_pages_[2].push_back(CreateLabel(L"Proxy user:", 36, 168, 84, 18));
    ed_proxy_user_ = CreateEdit(utf8_to_wide(settings_.get("proxyUser").as_string()), 124, 165, 130, 22, IDC_OPT_PROXY_USER);
    tab_pages_[2].push_back(CreateLabel(L"Password:", 264, 168, 66, 18));
    ed_proxy_pass_ = CreateEdit(utf8_to_wide(settings_.get("proxyPass").as_string()), 334, 165, 154, 22, IDC_OPT_PROXY_PASS, ES_PASSWORD);

    tab_pages_[2].push_back(CreateLabel(L"User-Agent:", 36, 198, 84, 18));
    ed_custom_ua_ = CreateEdit(utf8_to_wide(settings_.get("customUserAgent").as_string()), 124, 195, 364, 22, IDC_OPT_CUSTOM_UA);
    ::SendMessageW(ed_custom_ua_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Default: Syntax Downloader/2.0"));
    tab_pages_[2].push_back(CreateLabel(L"Connect timeout: 8s  |  Read timeout: 20s  |  Retries: 5", 36, 230, 440, 18));
    for (HWND h : {cmb_proxy_type_, ed_proxy_host_, ed_proxy_port_, ed_proxy_user_, ed_proxy_pass_, ed_custom_ua_}) {
        tab_pages_[2].push_back(h);
    }

    // Tab 3: File Types
    tab_pages_[3].push_back(CreateLabel(L"Files are automatically sorted into these categories by extension:", 24, 44, 460, 18));
    lv_filetypes_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_OPT_FILETYPES);
    lv_filetypes_.MoveWindow(ScaleDpi(24, hwnd_), ScaleDpi(68, hwnd_), ScaleDpi(472, hwnd_), ScaleDpi(220, hwnd_));
    lv_filetypes_.SetFont(font_);
    lv_filetypes_.InsertColumn(0, L"Category", ScaleDpi(120, hwnd_));
    lv_filetypes_.InsertColumn(1, L"Extensions", ScaleDpi(330, hwnd_));
    int row = 0;
    for (const auto& [k, entry] : settings_.get("categories").as_object()) {
        std::wstring name = utf8_to_wide(entry.get("name").as_string("Other"));
        std::string exts;
        for (const auto& e : entry.get("extensions").as_array()) {
            if (!exts.empty()) exts += "  ";
            exts += e.as_string();
        }
        if (exts.empty()) exts = "Any other file";
        lv_filetypes_.InsertItem(row, name, 0, row);
        lv_filetypes_.SetItemText(row, 1, utf8_to_wide(exts));
        ++row;
    }
    tab_pages_[3].push_back(lv_filetypes_.hwnd());

    // Tab 4: Updates & History
    tab_pages_[4].push_back(CreateGroupBox(L"Update checks", 24, 44, 472, 126));
    chk_auto_update_ = CreateCheckBox(L"Check for updates automatically", 36, 66, 440, 20, IDC_OPT_AUTO_UPDATE, settings_.get("autoCheckUpdates").as_bool(true));
    tab_pages_[4].push_back(chk_auto_update_);
    tab_pages_[4].push_back(CreateLabel(L"Update feed:", 36, 94, 80, 18));
    ed_update_url_ = CreateEdit(utf8_to_wide(settings_.get("updateFeedUrl").as_string()), 120, 91, 362, 22, IDC_OPT_UPDATE_URL);
    tab_pages_[4].push_back(ed_update_url_);
    lbl_update_status_ = CreateLabel(L"Not checked yet.", 36, 126, 330, 20, IDC_OPT_UPDATE_STATUS);
    btn_check_now_ = CreateButton(L"Check Now", 386, 122, 96, 24, IDC_OPT_CHECK_NOW);
    tab_pages_[4].push_back(lbl_update_status_);
    tab_pages_[4].push_back(btn_check_now_);

    tab_pages_[4].push_back(CreateGroupBox(L"Download history", 24, 180, 472, 84));
    HWND btn_exp = CreateButton(L"Export...", 36, 206, 100, 24, IDC_OPT_EXPORT);
    HWND btn_imp = CreateButton(L"Import...", 146, 206, 100, 24, IDC_OPT_IMPORT);
    HWND lbl_imp = CreateLabel(L"Imported entries are added paused so you can resume them when ready.", 36, 238, 446, 18);
    tab_pages_[4].push_back(btn_exp);
    tab_pages_[4].push_back(btn_imp);
    tab_pages_[4].push_back(lbl_imp);

    CreateButton(L"OK", 336, 356, 82, 26, IDOK, true);
    CreateButton(L"Cancel", 426, 356, 82, 26, IDCANCEL, false);

    SwitchTab(0);
}

void COptionsDialog::SwitchTab(int idx) {
    for (size_t i = 0; i < tab_pages_.size(); ++i) {
        int show = (static_cast<int>(i) == idx) ? SW_SHOW : SW_HIDE;
        for (HWND h : tab_pages_[i]) {
            if (h) ::ShowWindow(h, show);
        }
    }
}

void COptionsDialog::SaveAll() {
    wchar_t dir_buf[MAX_PATH * 2]{};
    ::GetWindowTextW(ed_dir_, dir_buf, MAX_PATH * 2);

    wchar_t conc_buf[32]{};
    ::GetWindowTextW(ed_concurrent_, conc_buf, 32);
    int conc = std::clamp(_wtoi(conc_buf), 1, 10);

    int segs = std::clamp(static_cast<int>(::SendMessageW(slider_segs_, TBM_GETPOS, 0, 0)), 1, 32);

    wchar_t spd_buf[64]{};
    ::GetWindowTextW(ed_speed_limit_, spd_buf, 64);
    uint64_t spd_kb = static_cast<uint64_t>(std::max(0LL, _wtoi64(spd_buf)));

    wchar_t upd_buf[2048]{};
    ::GetWindowTextW(ed_update_url_, upd_buf, 2048);

    wchar_t post_buf[1024]{}, phost_buf[256]{}, pport_buf[32]{}, puser_buf[128]{}, ppass_buf[128]{}, ua_buf[512]{};
    ::GetWindowTextW(ed_post_cmd_, post_buf, 1024);
    ::GetWindowTextW(ed_proxy_host_, phost_buf, 256);
    ::GetWindowTextW(ed_proxy_port_, pport_buf, 32);
    ::GetWindowTextW(ed_proxy_user_, puser_buf, 128);
    ::GetWindowTextW(ed_proxy_pass_, ppass_buf, 128);
    ::GetWindowTextW(ed_custom_ua_, ua_buf, 512);
    int p_idx = static_cast<int>(::SendMessageW(cmb_proxy_type_, CB_GETCURSEL, 0, 0));
    std::string ptype = (p_idx == 1) ? "http" : (p_idx == 2 ? "socks5" : "none");

    JsonValue upd = JsonValue::object();
    upd.set("downloadDir", wide_to_utf8(dir_buf));
    upd.set("startWithWindows", ::SendMessageW(chk_autostart_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("startMinimized", ::SendMessageW(chk_min_tray_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("closeToTray", ::SendMessageW(chk_close_tray_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("notifications", ::SendMessageW(chk_notif_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("clipboardMonitoring", ::SendMessageW(chk_clip_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("organizeByCategory", ::SendMessageW(chk_cat_dirs_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("maxConcurrent", conc);
    upd.set("maxSegments", segs);
    upd.set("shutdownAfterComplete", ::SendMessageW(chk_shutdown_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("autoVirusScan", ::SendMessageW(chk_virus_scan_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("duplicateAction", ::SendMessageW(chk_dup_ask_, BM_GETCHECK, 0, 0) == BST_CHECKED ? "ask" : "rename");
    upd.set("showProgressWindow", ::SendMessageW(chk_prog_win_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("postDownloadCommand", trim_ascii(wide_to_utf8(post_buf)));
    upd.set("speedLimit", spd_kb * 1024ULL);
    upd.set("proxyType", ptype);
    upd.set("proxyHost", trim_ascii(wide_to_utf8(phost_buf)));
    upd.set("proxyPort", std::clamp(_wtoi(pport_buf), 0, 65535));
    upd.set("proxyUser", wide_to_utf8(puser_buf));
    upd.set("proxyPass", wide_to_utf8(ppass_buf));
    upd.set("customUserAgent", trim_ascii(wide_to_utf8(ua_buf)));
    upd.set("autoCheckUpdates", ::SendMessageW(chk_auto_update_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    upd.set("updateFeedUrl", trim_ascii(wide_to_utf8(upd_buf)));
    int thm_idx = static_cast<int>(::SendMessageW(cmb_theme_, CB_GETCURSEL, 0, 0));
    const auto& themes = all_themes();
    if (thm_idx >= 0 && thm_idx < static_cast<int>(themes.size())) {
        upd.set("theme", themes[static_cast<size_t>(thm_idx)].id);
    }

    engine_.update_settings(upd);
    saved_ = true;
}

bool COptionsDialog::OnCommand(WORD id, WORD code, HWND) {
    if (id == IDC_OPT_BROWSE_DIR && code == BN_CLICKED) {
        wchar_t cur[MAX_PATH * 2]{};
        ::GetWindowTextW(ed_dir_, cur, MAX_PATH * 2);
        std::wstring chosen = BrowseForFolderDialog(hwnd_, L"Choose Default Download Folder", cur);
        if (!chosen.empty()) ::SetWindowTextW(ed_dir_, chosen.c_str());
        return true;
    }
    if (id == IDC_OPT_CHECK_NOW && code == BN_CLICKED) {
        ::SetWindowTextW(lbl_update_status_, L"Checking for updates...");
        ::UpdateWindow(hwnd_);
        ::EnableWindow(btn_check_now_, FALSE);
        auto res = engine_.check_for_updates();
        ::EnableWindow(btn_check_now_, TRUE);
        if (!res.ok) {
            ::SetWindowTextW(lbl_update_status_, utf8_to_wide(res.error).c_str());
        } else if (res.update_available) {
            std::wstring msg = L"Update available: v" + utf8_to_wide(res.remote_version);
            ::SetWindowTextW(lbl_update_status_, msg.c_str());
            CUpdateDialog dlg(res, &engine_);
            dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Update Available", 450, 340);
            if (dlg.install_launched()) {
                install_launched_ = true;
                EndDialog(IDOK);
            }
        } else {
            ::SetWindowTextW(lbl_update_status_, L"You are running the latest version.");
        }
        return true;
    }
    if (id == IDC_OPT_EXPORT && code == BN_CLICKED) {
        std::wstring path = BrowseForSaveFileDialog(hwnd_, L"Export Download History", L"syntax-downloads.json",
                                                    L"JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0");
        if (!path.empty()) {
            size_t cnt = 0;
            std::string err;
            if (engine_.export_downloads(path, cnt, err)) {
                std::wstring msg = L"Exported " + std::to_wstring(cnt) + L" download(s).";
                MessageBoxW(hwnd_, msg.c_str(), L"Export History", MB_ICONINFORMATION | MB_OK);
            } else {
                MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Export Error", MB_ICONERROR | MB_OK);
            }
        }
        return true;
    }
    if (id == IDC_OPT_IMPORT && code == BN_CLICKED) {
        std::wstring path = BrowseForOpenFileDialog(hwnd_, L"Import Download History");
        if (!path.empty()) {
            size_t cnt = 0;
            std::string err;
            if (engine_.import_downloads(path, cnt, err)) {
                saved_ = true;
                std::wstring msg = L"Imported " + std::to_wstring(cnt) + L" download(s) as paused.";
                MessageBoxW(hwnd_, msg.c_str(), L"Import History", MB_ICONINFORMATION | MB_OK);
            } else {
                MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Import Error", MB_ICONERROR | MB_OK);
            }
        }
        return true;
    }
    if (id == IDOK) {
        SaveAll();
        EndDialog(IDOK);
        return true;
    }
    return false;
}

LRESULT COptionsDialog::OnNotify(NMHDR* nm) {
    if (nm && nm->idFrom == IDC_OPT_TABS && nm->code == TCN_SELCHANGE) {
        SwitchTab(tabs_.GetCurSel());
        return 0;
    }
    return 0;
}

LRESULT COptionsDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_HSCROLL && reinterpret_cast<HWND>(lp) == slider_segs_) {
        LRESULT pos = ::SendMessageW(slider_segs_, TBM_GETPOS, 0, 0);
        ::SetWindowTextW(lbl_segs_, std::to_wstring(pos).c_str());
        return 0;
    }
    return CDialog::WndProc(msg, wp, lp);
}

// ── CExtensionDialog ──────────────────────────────────────────────────────────

CExtensionDialog::CExtensionDialog(engine::DownloadEngine& engine) : engine_(engine) {}

void CExtensionDialog::OnInitDialog() {
    bool has_ext_dir = !win32::resolve_resource_path(L"extension").empty();
    CreateLabel(
        L"Install the Syntax Downloader Browser Extension to catch downloads from Chrome, Edge, and Brave, "
        L"accelerate file transfers, and capture streaming media.",
        16, 16, 408, 40);
    CreateButton(L"Download Extension (.ZIP)", 16, 66, 180, 26, IDC_EXT_DOWNLOAD, true);
    if (has_ext_dir) {
        CreateButton(L"Open Extension Folder", 204, 66, 160, 26, IDC_EXT_OPEN_DIR);
    }
    CreateGroupBox(L"Quick setup", 16, 104, 408, 102);
    CreateLabel(
        has_ext_dir
            ? L"1. Download and extract the extension package (or open the extension folder).\r\n"
              L"2. Open chrome://extensions or edge://extensions and enable Developer mode.\r\n"
              L"3. Click Load unpacked and select the extension folder."
            : L"1. Click Download Extension (.ZIP) and extract the archive into a folder.\r\n"
              L"2. Open chrome://extensions or edge://extensions and enable Developer mode.\r\n"
              L"3. Click Load unpacked and select that extracted folder.",
        28, 126, 384, 70);
    CreateButton(L"Close", 344, 218, 80, 26, IDCANCEL);
}

bool CExtensionDialog::OnCommand(WORD id, WORD code, HWND) {
    if (id == IDC_EXT_DOWNLOAD && code == BN_CLICKED) {
        std::wstring saved;
        std::string err;
        if (engine_.download_extension_zip(saved, err)) {
            MessageBoxW(hwnd_, (L"Saved extension package to:\n" + saved).c_str(), L"Browser Extension", MB_ICONINFORMATION | MB_OK);
        } else {
            MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Browser Extension", MB_ICONERROR | MB_OK);
        }
        return true;
    }
    if (id == IDC_EXT_OPEN_DIR && code == BN_CLICKED) {
        std::wstring folder = win32::resolve_resource_path(L"extension");
        if (folder.empty()) {
            MessageBoxW(hwnd_, L"Could not locate the extension folder.", L"Browser Extension", MB_ICONWARNING | MB_OK);
        } else {
            win32::open_with_shell(folder);
        }
        return true;
    }
    return false;
}

// ── CUpdateDialog ─────────────────────────────────────────────────────────────

namespace {
struct UpdateProgressMsg {
    uint64_t downloaded = 0;
    uint64_t total = 0;
};
struct UpdateDoneMsg {
    bool ok = false;
    std::wstring installer_path;
    std::string error;
};
} // namespace

CUpdateDialog::CUpdateDialog(const engine::UpdateCheckResult& info, engine::DownloadEngine* engine)
    : info_(info),
      engine_(engine),
      alive_(std::make_shared<std::atomic<bool>>(true)),
      cancel_flag_(std::make_shared<std::atomic<uint8_t>>(0)) {}

CUpdateDialog::~CUpdateDialog() {
    if (alive_) alive_->store(false, std::memory_order_seq_cst);
    if (cancel_flag_) cancel_flag_->store(1, std::memory_order_seq_cst);
}

void CUpdateDialog::OnInitDialog() {
    std::wstring heading = L"A new version of Syntax Downloader is available.";
    CreateLabel(heading, 16, 14, 412, 20);
    std::wstring vers = L"Current: v" + utf8_to_wide(info_.current_version) +
                        L"    ->    Latest: v" + utf8_to_wide(info_.remote_version);
    CreateLabel(vers, 16, 38, 412, 20);
    CreateLabel(L"What's new:", 16, 64, 200, 18);

    std::wstring notes;
    for (const auto& item : info_.changelog) {
        notes += L"\u2022 " + utf8_to_wide(item) + L"\r\n";
    }
    if (notes.empty()) notes = L"Performance and reliability improvements.";
    CreateEdit(notes, 16, 86, 412, 128, 999, ES_MULTILINE | ES_READONLY | WS_VSCROLL);

    pb_prog_ = CreateWindowExW(0, PROGRESS_CLASSW, nullptr, WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
                               ScaleDpi(16, hwnd_), ScaleDpi(224, hwnd_), ScaleDpi(412, hwnd_), ScaleDpi(18, hwnd_),
                               hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_UPD_PROGRESS)),
                               GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(pb_prog_, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    lbl_prog_ = CreateLabel(L"Ready to download update.", 16, 248, 412, 18, IDC_UPD_STATUS);

    btn_dl_ = CreateButton(L"Update Now", 196, 274, 140, 26, IDC_UPD_DOWNLOAD, true);
    CreateButton(L"Later", 346, 274, 82, 26, IDCANCEL);
}

bool CUpdateDialog::OnCommand(WORD id, WORD code, HWND) {
    if (id == IDC_UPD_DOWNLOAD && code == BN_CLICKED) {
        if (!engine_) {
            MessageBoxW(hwnd_, L"In-app updater is unavailable in this dialog context.", L"Update Error", MB_ICONERROR | MB_OK);
            return true;
        }
        ::EnableWindow(btn_dl_, FALSE);
        ::SetWindowTextW(lbl_prog_, L"Downloading update inside Syntax Downloader...");
        HWND target = hwnd_;
        auto alive = alive_;
        auto cancel = cancel_flag_;
        auto info = info_;
        engine::DownloadEngine* eng = engine_;
        std::thread([target, alive, cancel, info, eng]() {
            std::wstring inst_path;
            std::string err;
            bool ok = eng->download_and_launch_update(
                info, cancel.get(),
                [target, alive](uint64_t dl, uint64_t tot) {
                    if (!alive->load(std::memory_order_seq_cst)) return;
                    auto* pm = new UpdateProgressMsg{dl, tot};
                    if (!::PostMessageW(target, WM_APP_UPD_PROGRESS, 0, reinterpret_cast<LPARAM>(pm))) {
                        delete pm;
                    }
                },
                inst_path, err);
            auto* dm = new UpdateDoneMsg{ok, std::move(inst_path), std::move(err)};
            if (!alive->load(std::memory_order_seq_cst) ||
                !::PostMessageW(target, WM_APP_UPD_DONE, 0, reinterpret_cast<LPARAM>(dm))) {
                delete dm;
            }
        }).detach();
        return true;
    }
    if (id == IDCANCEL && code == BN_CLICKED) {
        if (cancel_flag_) cancel_flag_->store(1, std::memory_order_seq_cst);
        EndDialog(IDCANCEL);
        return true;
    }
    return false;
}

LRESULT CUpdateDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_APP_UPD_PROGRESS) {
        auto* pm = reinterpret_cast<UpdateProgressMsg*>(lp);
        if (pm) {
            int pct = pm->total > 0 ? static_cast<int>(std::min<uint64_t>(100ULL, (pm->downloaded * 100ULL) / pm->total)) : 0;
            ::SendMessageW(pb_prog_, PBM_SETPOS, static_cast<WPARAM>(pct), 0);
            std::wstring txt = L"Downloaded: " + utf8_to_wide(format_bytes(pm->downloaded));
            if (pm->total > 0) txt += L" / " + utf8_to_wide(format_bytes(pm->total)) + L" (" + std::to_wstring(pct) + L"%)";
            ::SetWindowTextW(lbl_prog_, txt.c_str());
            delete pm;
        }
        return 0;
    }
    if (msg == WM_APP_UPD_DONE) {
        auto* dm = reinterpret_cast<UpdateDoneMsg*>(lp);
        if (dm) {
            if (!dm->ok) {
                ::EnableWindow(btn_dl_, TRUE);
                ::SetWindowTextW(lbl_prog_, utf8_to_wide(dm->error).c_str());
                MessageBoxW(hwnd_, utf8_to_wide(dm->error).c_str(), L"Update Error", MB_ICONERROR | MB_OK);
            } else {
                ::SendMessageW(pb_prog_, PBM_SETPOS, 100, 0);
                ::SetWindowTextW(lbl_prog_, L"Installing update & restarting app...");
                ::UpdateWindow(hwnd_);
                std::string launch_err;
                if (!engine_ || !engine_->launch_in_app_update_installer(dm->installer_path, launch_err)) {
                    ::EnableWindow(btn_dl_, TRUE);
                    std::wstring werr = utf8_to_wide(launch_err.empty() ? "Could not start silent updater." : launch_err);
                    ::SetWindowTextW(lbl_prog_, werr.c_str());
                    MessageBoxW(hwnd_, werr.c_str(), L"Update Error", MB_ICONERROR | MB_OK);
                } else {
                    install_launched_ = true;
                    EndDialog(IDOK);
                }
            }
            delete dm;
        }
        return 0;
    }
    return CDialog::WndProc(msg, wp, lp);
}

// ── CMediaFormatDialog ────────────────────────────────────────────────────────

CMediaFormatDialog::CMediaFormatDialog(std::string url)
    : url_(std::move(url)), alive_(std::make_shared<std::atomic<bool>>(true)) {}

CMediaFormatDialog::~CMediaFormatDialog() {
    if (alive_) alive_->store(false, std::memory_order_seq_cst);
}

void CMediaFormatDialog::OnInitDialog() {
    lbl_title_ = CreateLabel(L"Inspecting URL with yt-dlp (formats & playlist)...", 16, 14, 476, 20, IDC_MEDIA_TITLE);

    CreateLabel(L"Format & Quality:", 16, 44, 110, 18);
    cmb_format_ = CreateWindowExW(
        0, WC_COMBOBOXW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        ScaleDpi(130, hwnd_), ScaleDpi(41, hwnd_), ScaleDpi(362, hwnd_), ScaleDpi(180, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MEDIA_FORMAT)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(cmb_format_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    probe_.formats = {
        {"best", "Best Quality Video (MP4)", false},
        {"4k", "Ultra HD 2160p / 4K (MP4)", false},
        {"1080p", "Full HD 1080p (MP4)", false},
        {"720p", "HD 720p (MP4)", false},
        {"480p", "SD 480p (MP4)", false},
        {"mp3_320", "Audio Only MP3 (320 kbps)", true},
        {"mp3_192", "Audio Only MP3 (192 kbps)", true},
        {"mp3_128", "Audio Only MP3 (128 kbps)", true},
        {"m4a", "Audio Only M4A (AAC)", true}
    };
    for (const auto& f : probe_.formats) {
        ::SendMessageW(cmb_format_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(utf8_to_wide(f.label).c_str()));
    }
    ::SendMessageW(cmb_format_, CB_SETCURSEL, 0, 0);

    chk_thumb_ = CreateCheckBox(L"Embed thumbnail cover art (when supported)", 16, 74, 280, 20, IDC_MEDIA_THUMB, false);
    chk_subs_ = CreateCheckBox(L"Download English subtitles", 304, 74, 196, 20, IDC_MEDIA_SUBS, false);

    lbl_pl_ = CreateLabel(L"Playlist items (if URL is a playlist):", 16, 102, 320, 18, IDC_MEDIA_PL_LBL);
    lv_playlist_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_MEDIA_PL_LIST);
    ListView_SetExtendedListViewStyle(
        lv_playlist_.hwnd(),
        LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);
    lv_playlist_.SetFont(font_);
    lv_playlist_.MoveWindow(ScaleDpi(16, hwnd_), ScaleDpi(124, hwnd_), ScaleDpi(476, hwnd_), ScaleDpi(200, hwnd_));
    lv_playlist_.InsertColumn(0, L"Title", ScaleDpi(380, hwnd_));
    lv_playlist_.InsertColumn(1, L"Duration", ScaleDpi(76, hwnd_), LVCFMT_RIGHT);

    CreateButton(L"Apply", 316, 336, 86, 26, IDOK, true);
    CreateButton(L"Cancel", 408, 336, 84, 26, IDCANCEL);

    HWND target = hwnd_;
    auto alive = alive_;
    std::string u = url_;
    std::thread([target, alive, u]() {
        auto* pr = new engine::MediaProbeResult();
        engine::probe_media_url(u, *pr);
        if (!alive->load(std::memory_order_seq_cst) ||
            !::PostMessageW(target, WM_APP_MEDIA_PROBED, 0, reinterpret_cast<LPARAM>(pr))) {
            delete pr;
        }
    }).detach();
}

LRESULT CMediaFormatDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_APP_MEDIA_PROBED) {
        auto* pr = reinterpret_cast<engine::MediaProbeResult*>(lp);
        if (pr) {
            if (!pr->ok) {
                ::SetWindowTextW(lbl_title_, utf8_to_wide("Probe note: " + pr->error).c_str());
            } else {
                probe_.title = pr->title;
                probe_.is_playlist = pr->is_playlist;
                probe_.entries = std::move(pr->entries);
                ::SetWindowTextW(lbl_title_, utf8_to_wide(probe_.title).c_str());
                lv_playlist_.DeleteAllItems();
                if (probe_.is_playlist && !probe_.entries.empty()) {
                    ::SetWindowTextW(lbl_pl_, (L"Playlist (" + std::to_wstring(probe_.entries.size()) + L" items) - check items to queue:").c_str());
                    for (size_t i = 0; i < probe_.entries.size(); ++i) {
                        int r = lv_playlist_.InsertItem(static_cast<int>(i), utf8_to_wide(probe_.entries[i].title), -1, static_cast<LPARAM>(i));
                        lv_playlist_.SetItemText(r, 1, utf8_to_wide(probe_.entries[i].duration));
                        ListView_SetCheckState(lv_playlist_.hwnd(), r, TRUE);
                    }
                } else {
                    ::SetWindowTextW(lbl_pl_, L"Single video / stream detected.");
                }
            }
            delete pr;
        }
        return 0;
    }
    return CDialog::WndProc(msg, wp, lp);
}

bool CMediaFormatDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code == BN_CLICKED && id == IDOK) {
        int sel = static_cast<int>(::SendMessageW(cmb_format_, CB_GETCURSEL, 0, 0));
        if (sel >= 0 && sel < static_cast<int>(probe_.formats.size())) {
            format_id_ = probe_.formats[static_cast<size_t>(sel)].id;
            format_label_ = probe_.formats[static_cast<size_t>(sel)].label;
        }
        embed_thumb_ = (::SendMessageW(chk_thumb_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        write_subs_ = (::SendMessageW(chk_subs_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        playlist_urls_.clear();
        if (probe_.is_playlist) {
            for (int r = 0; r < lv_playlist_.GetItemCount(); ++r) {
                if (ListView_GetCheckState(lv_playlist_.hwnd(), r) != FALSE && r < static_cast<int>(probe_.entries.size())) {
                    playlist_urls_.push_back(probe_.entries[static_cast<size_t>(r)].url);
                }
            }
        }
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CQueuesDialog ─────────────────────────────────────────────────────────────

CQueuesDialog::CQueuesDialog(engine::DownloadEngine& engine) : engine_(engine) {}

void CQueuesDialog::OnInitDialog() {
    queues_ = engine_.get_queues();

    lv_queues_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_Q_LIST);
    lv_queues_.SetFont(font_);
    lv_queues_.MoveWindow(ScaleDpi(14, hwnd_), ScaleDpi(14, hwnd_), ScaleDpi(516, hwnd_), ScaleDpi(160, hwnd_));
    lv_queues_.InsertColumn(0, L"Queue Name", ScaleDpi(155, hwnd_));
    lv_queues_.InsertColumn(1, L"Concurrent", ScaleDpi(80, hwnd_), LVCFMT_RIGHT);
    lv_queues_.InsertColumn(2, L"Schedule Window", ScaleDpi(150, hwnd_));
    lv_queues_.InsertColumn(3, L"On Completion", ScaleDpi(110, hwnd_));

    CreateGroupBox(L"Queue properties", 14, 184, 516, 128);
    CreateLabel(L"Queue name:", 26, 208, 86, 18);
    ed_name_ = CreateEdit(L"", 116, 205, 160, 22, IDC_Q_NAME);
    CreateLabel(L"Max concurrent:", 292, 208, 102, 18);
    ed_conc_ = CreateEdit(L"3", 398, 205, 56, 22, IDC_Q_CONC, ES_NUMBER);

    CreateLabel(L"Start (HH:MM):", 26, 240, 86, 18);
    ed_start_ = CreateEdit(L"", 116, 237, 74, 22, IDC_Q_START);
    CreateLabel(L"Stop (HH:MM):", 202, 240, 84, 18);
    ed_end_ = CreateEdit(L"", 290, 237, 74, 22, IDC_Q_END);

    CreateLabel(L"When empty:", 26, 272, 86, 18);
    cmb_post_ = CreateWindowExW(
        0, WC_COMBOBOXW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        ScaleDpi(116, hwnd_), ScaleDpi(269, hwnd_), ScaleDpi(160, hwnd_), ScaleDpi(120, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_Q_POST)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(cmb_post_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    for (const wchar_t* p : {L"none", L"beep", L"sleep", L"shutdown"}) {
        ::SendMessageW(cmb_post_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(p));
    }
    ::SendMessageW(cmb_post_, CB_SETCURSEL, 0, 0);

    CreateButton(L"Add / Update", 292, 268, 108, 24, IDC_Q_ADD_UPD);
    CreateButton(L"Delete", 408, 268, 108, 24, IDC_Q_DEL);

    CreateButton(L"Start Queue", 14, 326, 98, 26, IDC_Q_RUN);
    CreateButton(L"Stop Queue", 120, 326, 98, 26, IDC_Q_STOP);
    CreateButton(L"Save & Close", 344, 326, 100, 26, IDOK, true);
    CreateButton(L"Cancel", 450, 326, 80, 26, IDCANCEL);

    RefreshList();
    if (!queues_.empty()) LoadSelection(0);
}

void CQueuesDialog::RefreshList() {
    lv_queues_.DeleteAllItems();
    for (size_t i = 0; i < queues_.size(); ++i) {
        const auto& q = queues_[i];
        int r = lv_queues_.InsertItem(static_cast<int>(i), utf8_to_wide(q.name), -1, static_cast<LPARAM>(i));
        lv_queues_.SetItemText(r, 1, std::to_wstring(q.max_concurrent));
        std::wstring sched = (!q.start_time.empty() && !q.end_time.empty())
            ? utf8_to_wide(q.start_time + " - " + q.end_time)
            : L"Manual";
        lv_queues_.SetItemText(r, 2, sched);
        lv_queues_.SetItemText(r, 3, utf8_to_wide(q.post_action));
    }
}

void CQueuesDialog::LoadSelection(int row) {
    if (row < 0 || row >= static_cast<int>(queues_.size())) return;
    const auto& q = queues_[static_cast<size_t>(row)];
    ::SetWindowTextW(ed_name_, utf8_to_wide(q.name).c_str());
    ::SetWindowTextW(ed_conc_, std::to_wstring(q.max_concurrent).c_str());
    ::SetWindowTextW(ed_start_, utf8_to_wide(q.start_time).c_str());
    ::SetWindowTextW(ed_end_, utf8_to_wide(q.end_time).c_str());
    int pi = 0;
    if (q.post_action == "beep") pi = 1;
    else if (q.post_action == "sleep") pi = 2;
    else if (q.post_action == "shutdown") pi = 3;
    ::SendMessageW(cmb_post_, CB_SETCURSEL, pi, 0);
}

LRESULT CQueuesDialog::OnNotify(NMHDR* nm) {
    if (nm && nm->idFrom == IDC_Q_LIST && nm->code == LVN_ITEMCHANGED) {
        auto* nmlv = reinterpret_cast<NMLISTVIEW*>(nm);
        if ((nmlv->uNewState & LVIS_SELECTED) != 0) {
            LoadSelection(nmlv->iItem);
        }
    }
    return 0;
}

bool CQueuesDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code != BN_CLICKED) return false;
    if (id == IDC_Q_ADD_UPD) {
        wchar_t nb[128]{}, cb[32]{}, sb[32]{}, eb[32]{}, pb[32]{};
        ::GetWindowTextW(ed_name_, nb, 128);
        ::GetWindowTextW(ed_conc_, cb, 32);
        ::GetWindowTextW(ed_start_, sb, 32);
        ::GetWindowTextW(ed_end_, eb, 32);
        ::GetWindowTextW(cmb_post_, pb, 32);
        std::string name = trim_ascii(wide_to_utf8(nb));
        if (name.empty()) {
            MessageBoxW(hwnd_, L"Enter a queue name.", L"Queues", MB_ICONWARNING | MB_OK);
            return true;
        }
        engine::QueueConfig qc;
        qc.name = name;
        qc.max_concurrent = std::clamp(_wtoi(cb), 1, 16);
        qc.start_time = trim_ascii(wide_to_utf8(sb));
        qc.end_time = trim_ascii(wide_to_utf8(eb));
        qc.post_action = to_lower_ascii(trim_ascii(wide_to_utf8(pb)));
        bool replaced = false;
        for (auto& existing : queues_) {
            if (iequals_ascii(existing.name, qc.name)) {
                existing = qc;
                replaced = true;
                break;
            }
        }
        if (!replaced) queues_.push_back(qc);
        RefreshList();
        return true;
    }
    if (id == IDC_Q_DEL) {
        auto sel = lv_queues_.GetSelectedIndices();
        if (sel.empty()) return true;
        int idx = sel[0];
        if (idx >= 0 && idx < static_cast<int>(queues_.size())) {
            if (iequals_ascii(queues_[static_cast<size_t>(idx)].name, "Main Queue")) {
                MessageBoxW(hwnd_, L"Main Queue cannot be removed.", L"Queues", MB_ICONINFORMATION | MB_OK);
                return true;
            }
            queues_.erase(queues_.begin() + idx);
            RefreshList();
        }
        return true;
    }
    if (id == IDC_Q_RUN || id == IDC_Q_STOP) {
        wchar_t nb[128]{};
        ::GetWindowTextW(ed_name_, nb, 128);
        std::string qn = trim_ascii(wide_to_utf8(nb));
        if (qn.empty()) qn = "Main Queue";
        engine_.save_queues(queues_);
        modified_ = true;
        if (id == IDC_Q_RUN) engine_.start_queue(qn);
        else engine_.stop_queue(qn);
        return true;
    }
    if (id == IDOK) {
        engine_.save_queues(queues_);
        modified_ = true;
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CDuplicateDialog ──────────────────────────────────────────────────────────

CDuplicateDialog::CDuplicateDialog(std::wstring filename, bool can_resume)
    : filename_(std::move(filename)), can_resume_(can_resume) {}

void CDuplicateDialog::OnInitDialog() {
    std::wstring msg = L"\"" + filename_ + L"\" already exists in your downloads or destination folder.\r\nHow would you like to proceed?";
    CreateLabel(msg, 16, 16, 408, 42);

    HWND b_res = CreateButton(L"Resume Existing", 16, 72, 114, 26, IDC_DUP_RESUME, can_resume_);
    ::EnableWindow(b_res, can_resume_ ? TRUE : FALSE);
    CreateButton(L"Rename New", 136, 72, 98, 26, IDC_DUP_RENAME, !can_resume_);
    CreateButton(L"Overwrite", 240, 72, 90, 26, IDC_DUP_OVERWRITE);
    CreateButton(L"Cancel", 336, 72, 86, 26, IDCANCEL);
}

bool CDuplicateDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code != BN_CLICKED) return false;
    if (id == IDC_DUP_RESUME) { choice_ = Choice::Resume; EndDialog(IDOK); return true; }
    if (id == IDC_DUP_RENAME) { choice_ = Choice::Rename; EndDialog(IDOK); return true; }
    if (id == IDC_DUP_OVERWRITE) { choice_ = Choice::Overwrite; EndDialog(IDOK); return true; }
    return false;
}

// ── CRefreshUrlDialog ─────────────────────────────────────────────────────────

CRefreshUrlDialog::CRefreshUrlDialog(std::wstring filename, std::string old_url)
    : filename_(std::move(filename)), old_url_(std::move(old_url)) {}

void CRefreshUrlDialog::OnInitDialog() {
    CreateLabel(L"File:", 16, 16, 76, 18);
    CreateEdit(filename_, 96, 13, 396, 22, -1, ES_READONLY);

    CreateLabel(L"Old URL:", 16, 46, 76, 18);
    CreateEdit(utf8_to_wide(old_url_), 96, 43, 396, 22, -1, ES_READONLY);

    CreateLabel(L"New URL:", 16, 76, 76, 18);
    std::wstring pre = L"";
    if (auto clip = win32::get_clipboard_text(hwnd_)) {
        std::string s = trim_ascii(*clip);
        if (s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0) pre = utf8_to_wide(s);
    }
    ed_new_ = CreateEdit(pre, 96, 73, 326, 22, IDC_REF_NEW);
    CreateButton(L"Paste", 428, 73, 64, 22, IDC_REF_PASTE);

    CreateButton(L"Update & Resume", 282, 114, 120, 26, IDOK, true);
    CreateButton(L"Cancel", 410, 114, 82, 26, IDCANCEL);
}

bool CRefreshUrlDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code != BN_CLICKED) return false;
    if (id == IDC_REF_PASTE) {
        if (auto clip = win32::get_clipboard_text(hwnd_)) {
            ::SetWindowTextW(ed_new_, utf8_to_wide(trim_ascii(*clip)).c_str());
        }
        return true;
    }
    if (id == IDOK) {
        wchar_t buf[4096]{};
        ::GetWindowTextW(ed_new_, buf, 4096);
        std::string cand = trim_ascii(wide_to_utf8(buf));
        if (!engine::parse_url(cand)) {
            MessageBoxW(hwnd_, L"Enter a valid replacement HTTP/HTTPS URL.", L"Refresh Download Link", MB_ICONWARNING | MB_OK);
            return true;
        }
        new_url_ = std::move(cand);
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CPropertiesDialog ─────────────────────────────────────────────────────────

CPropertiesDialog::CPropertiesDialog(const engine::Download& dl) : dl_(dl) {}

void CPropertiesDialog::OnInitDialog() {
    auto row = [&](int y, const wchar_t* label, const std::wstring& val) {
        CreateLabel(label, 16, y, 100, 18);
        CreateEdit(val, 120, y - 2, 396, 20, -1, ES_READONLY);
    };
    row(14, L"File name:", utf8_to_wide(dl_.filename));
    row(40, L"URL:", utf8_to_wide(dl_.url));
    row(66, L"Save folder:", utf8_to_wide(dl_.save_dir));
    row(92, L"Status:", utf8_to_wide(dl_.status + (dl_.stage.empty() ? "" : " (" + dl_.stage + ")")));
    if (dl_.error && !dl_.error->empty()) {
        row(118, L"Error:", utf8_to_wide(*dl_.error));
    }
    row(144, L"Size:", utf8_to_wide(format_bytes(dl_.total_size > 0 ? dl_.total_size : dl_.downloaded_size)));
    row(170, L"Downloaded:", utf8_to_wide(format_bytes(dl_.downloaded_size)));
    size_t conns = dl_.segments.empty() ? static_cast<size_t>(dl_.max_segments) : dl_.segments.size();
    row(196, L"Connections:", std::to_wstring(conns));
    row(222, L"Date added:", utf8_to_wide(format_local_datetime(dl_.date_added)));
    row(248, L"Completed:", dl_.date_completed ? utf8_to_wide(format_local_datetime(*dl_.date_completed)) : L"-");

    std::wstring cksum = dl_.expected_sha256.empty()
        ? L"Not set"
        : (dl_.hash_verified ? L"SHA-256 verified" : L"Expected: " + utf8_to_wide(dl_.expected_sha256));
    CreateLabel(L"Checksum:", 16, 274, 100, 18);
    lbl_checksum_ = CreateEdit(cksum, 120, 272, 396, 20, IDC_PROP_CHECKSUM_VAL, ES_READONLY);

    CreateLabel(L"Segments:", 16, 300, 100, 18);
    lv_segments_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_PROP_SEGS);
    lv_segments_.SetFont(font_);
    lv_segments_.MoveWindow(ScaleDpi(16, hwnd_), ScaleDpi(318, hwnd_), ScaleDpi(500, hwnd_), ScaleDpi(108, hwnd_));
    lv_segments_.InsertColumn(0, L"#", ScaleDpi(44, hwnd_));
    lv_segments_.InsertColumn(1, L"Byte Range", ScaleDpi(185, hwnd_));
    lv_segments_.InsertColumn(2, L"Downloaded", ScaleDpi(145, hwnd_), LVCFMT_RIGHT);
    lv_segments_.InsertColumn(3, L"Progress", ScaleDpi(95, hwnd_), LVCFMT_RIGHT);

    if (!dl_.segments.empty()) {
        for (size_t i = 0; i < dl_.segments.size(); ++i) {
            const auto& s = dl_.segments[i];
            uint64_t len = (s.end >= s.start) ? (s.end - s.start + 1) : 0;
            int pct = len > 0 ? static_cast<int>(std::min<uint64_t>(100ULL, (s.downloaded * 100ULL) / len)) : 0;
            int row_idx = lv_segments_.InsertItem(static_cast<int>(i), std::to_wstring(s.index + 1), -1, 0);
            std::wstring range = std::to_wstring(s.start) + L" - " + std::to_wstring(s.end);
            lv_segments_.SetItemText(row_idx, 1, range);
            lv_segments_.SetItemText(row_idx, 2, utf8_to_wide(format_bytes(s.downloaded)) + L" / " + utf8_to_wide(format_bytes(len)));
            lv_segments_.SetItemText(row_idx, 3, std::to_wstring(pct) + L"%");
        }
    } else {
        int pct = static_cast<int>(std::clamp(std::lround(dl_.progress), 0L, 100L));
        int row_idx = lv_segments_.InsertItem(0, L"1", -1, 0);
        std::wstring range = dl_.total_size > 0
            ? (L"0 - " + std::to_wstring(dl_.total_size - 1))
            : L"Stream / Single connection";
        lv_segments_.SetItemText(row_idx, 1, range);
        lv_segments_.SetItemText(row_idx, 2, utf8_to_wide(format_bytes(dl_.downloaded_size)));
        lv_segments_.SetItemText(row_idx, 3, std::to_wstring(pct) + L"%");
    }

    HWND btn_open = CreateButton(L"Open File", 16, 434, 92, 26, IDC_PROP_OPEN_FILE);
    ::EnableWindow(btn_open, dl_.status == "complete" ? TRUE : FALSE);
    CreateButton(L"Open Folder", 114, 434, 96, 26, IDC_PROP_OPEN_FOLDER);
    CreateButton(L"Copy URL", 216, 434, 88, 26, IDC_PROP_COPY_URL);
    if (dl_.status == "complete") {
        CreateButton(L"Verify SHA-256", 310, 434, 114, 26, IDC_PROP_VERIFY);
    }
    CreateButton(L"OK", 436, 434, 80, 26, IDOK, true);
}

bool CPropertiesDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code != BN_CLICKED) return false;
    if (id == IDC_PROP_OPEN_FILE) {
        std::wstring full = win32::join_path(utf8_to_wide(dl_.save_dir), utf8_to_wide(dl_.filename));
        win32::open_with_shell(full);
        return true;
    }
    if (id == IDC_PROP_OPEN_FOLDER) {
        std::wstring full = win32::join_path(utf8_to_wide(dl_.save_dir), utf8_to_wide(dl_.filename));
        if (win32::file_exists(full)) {
            std::wstring args = L"/select,\"" + full + L"\"";
            ShellExecuteW(hwnd_, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
        } else {
            win32::open_with_shell(utf8_to_wide(dl_.save_dir));
        }
        return true;
    }
    if (id == IDC_PROP_COPY_URL) {
        win32::set_clipboard_text(hwnd_, dl_.url);
        return true;
    }
    if (id == IDC_PROP_VERIFY) {
        std::wstring full = win32::join_path(utf8_to_wide(dl_.save_dir), utf8_to_wide(dl_.filename));
        std::string err;
        auto digest = engine::sha256_file(full, &err);
        if (!digest) {
            MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"SHA-256", MB_ICONERROR | MB_OK);
        } else {
            ::SetWindowTextW(lbl_checksum_, utf8_to_wide(*digest).c_str());
        }
        return true;
    }
    return false;
}

// ── CBatchDownloadDialog ──────────────────────────────────────────────────────

CBatchDownloadDialog::CBatchDownloadDialog(const JsonValue& settings) : settings_(settings) {}

void CBatchDownloadDialog::OnInitDialog() {
    CreateLabel(L"Enter URLs (one per line) or wildcard ranges like https://host/part_[01..10].zip:", 14, 12, 430, 18);
    CreateButton(L"Paste", 456, 8, 66, 22, IDC_BATCH_PASTE);

    ed_urls_ = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
        ScaleDpi(14, hwnd_), ScaleDpi(34, hwnd_), ScaleDpi(508, hwnd_), ScaleDpi(176, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BATCH_URLS)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(ed_urls_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    lbl_count_ = CreateLabel(L"Expanded URLs: 0", 14, 218, 250, 18, IDC_BATCH_COUNT);

    if (auto clip_opt = win32::get_clipboard_text(hwnd_)) {
        std::wstring clip = utf8_to_wide(*clip_opt);
        if (clip.rfind(L"http://", 0) == 0 || clip.rfind(L"https://", 0) == 0) {
            ::SetWindowTextW(ed_urls_, clip.c_str());
            UpdatePreviewCount();
        }
    }

    CreateLabel(L"Save folder:", 14, 248, 86, 18);
    ed_dir_ = CreateEdit(utf8_to_wide(settings_.get("downloadDir").as_string()), 106, 245, 336, 22, IDC_BATCH_DIR);
    CreateButton(L"Browse...", 448, 245, 74, 22, IDC_BATCH_BROWSE);

    uint64_t def_segs = std::clamp<uint64_t>(settings_.get("maxSegments").as_uint64(8), 1, 16);
    CreateLabel(L"Connections:", 14, 282, 86, 18);
    slider_segs_ = CreateWindowExW(
        0, TRACKBAR_CLASSW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_AUTOTICKS,
        ScaleDpi(104, hwnd_), ScaleDpi(278, hwnd_), ScaleDpi(260, hwnd_), ScaleDpi(26, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BATCH_SEGS)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(slider_segs_, TBM_SETRANGE, TRUE, MAKELPARAM(1, 16));
    ::SendMessageW(slider_segs_, TBM_SETPOS, TRUE, static_cast<LPARAM>(def_segs));
    lbl_segs_ = CreateLabel(std::to_wstring(def_segs), 372, 282, 36, 18, IDC_BATCH_SEG_VAL);

    chk_start_ = CreateCheckBox(L"Start batch downloads immediately", 14, 314, 260, 20, IDC_BATCH_START, true);

    CreateButton(L"Add Batch", 342, 344, 88, 26, IDOK, true);
    CreateButton(L"Cancel", 436, 344, 86, 26, IDCANCEL);
}

void CBatchDownloadDialog::UpdatePreviewCount() {
    int len = ::GetWindowTextLengthW(ed_urls_);
    std::wstring raw(static_cast<size_t>(std::max(0, len)) + 1, L'\0');
    if (len > 0) ::GetWindowTextW(ed_urls_, raw.data(), len + 1);
    raw.resize(static_cast<size_t>(std::max(0, len)));
    auto urls = engine::parse_batch_urls(wide_to_utf8(raw), 500);
    std::wstring lbl = L"Expanded URLs: " + std::to_wstring(urls.size());
    ::SetWindowTextW(lbl_count_, lbl.c_str());
}

LRESULT CBatchDownloadDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_HSCROLL && reinterpret_cast<HWND>(lp) == slider_segs_) {
        LRESULT pos = ::SendMessageW(slider_segs_, TBM_GETPOS, 0, 0);
        ::SetWindowTextW(lbl_segs_, std::to_wstring(pos).c_str());
        return 0;
    }
    return CDialog::WndProc(msg, wp, lp);
}

bool CBatchDownloadDialog::OnCommand(WORD id, WORD code, HWND) {
    if (id == IDC_BATCH_URLS && code == EN_CHANGE) {
        UpdatePreviewCount();
        return true;
    }
    if (code != BN_CLICKED) return false;
    if (id == IDC_BATCH_PASTE) {
        if (auto clip_opt = win32::get_clipboard_text(hwnd_)) {
            std::wstring clip = utf8_to_wide(*clip_opt);
            if (!clip.empty()) {
                int len = ::GetWindowTextLengthW(ed_urls_);
                std::wstring cur(static_cast<size_t>(std::max(0, len)) + 1, L'\0');
                if (len > 0) ::GetWindowTextW(ed_urls_, cur.data(), len + 1);
                cur.resize(static_cast<size_t>(std::max(0, len)));
                if (!cur.empty() && cur.back() != L'\n') cur += L"\r\n";
                cur += clip;
                ::SetWindowTextW(ed_urls_, cur.c_str());
                UpdatePreviewCount();
            }
        }
        return true;
    }
    if (id == IDC_BATCH_BROWSE) {
        wchar_t buf[MAX_PATH]{};
        ::GetWindowTextW(ed_dir_, buf, MAX_PATH);
        std::wstring picked = BrowseForFolderDialog(hwnd_, L"Select Batch Download Folder", buf);
        if (!picked.empty()) ::SetWindowTextW(ed_dir_, picked.c_str());
        return true;
    }
    if (id == IDOK) {
        int len = ::GetWindowTextLengthW(ed_urls_);
        std::wstring raw(static_cast<size_t>(std::max(0, len)) + 1, L'\0');
        if (len > 0) ::GetWindowTextW(ed_urls_, raw.data(), len + 1);
        raw.resize(static_cast<size_t>(std::max(0, len)));

        out_.urls = engine::parse_batch_urls(wide_to_utf8(raw), 500);
        if (out_.urls.empty()) {
            MessageBoxW(hwnd_, L"Enter at least one valid http:// or https:// URL.", L"Batch Download", MB_ICONWARNING | MB_OK);
            return true;
        }
        wchar_t dir_buf[MAX_PATH]{};
        ::GetWindowTextW(ed_dir_, dir_buf, MAX_PATH);
        out_.save_dir = wide_to_utf8(dir_buf);
        out_.max_segments = static_cast<uint64_t>(std::clamp<LRESULT>(::SendMessageW(slider_segs_, TBM_GETPOS, 0, 0), 1, 16));
        out_.start_immediate = (::SendMessageW(chk_start_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CSiteGrabberDialog ────────────────────────────────────────────────────────

namespace {
struct SiteGrabAsyncResult {
    bool ok = false;
    std::vector<engine::GrabbedLink> links;
    std::string err;
};
} // namespace

CSiteGrabberDialog::CSiteGrabberDialog(const JsonValue& settings)
    : settings_(settings), alive_(std::make_shared<std::atomic<bool>>(true)) {}

CSiteGrabberDialog::~CSiteGrabberDialog() {
    if (alive_) alive_->store(false, std::memory_order_seq_cst);
}

void CSiteGrabberDialog::OnInitDialog() {
    CreateLabel(L"Webpage URL:", 14, 14, 88, 18);
    ed_url_ = CreateEdit(L"https://", 104, 11, 404, 22, IDC_GRAB_URL);
    btn_scan_ = CreateButton(L"Scan Page", 514, 11, 90, 22, IDC_GRAB_SCAN);

    if (auto clip_opt = win32::get_clipboard_text(hwnd_)) {
        std::wstring clip = utf8_to_wide(*clip_opt);
        if (clip.rfind(L"http://", 0) == 0 || clip.rfind(L"https://", 0) == 0) {
            ::SetWindowTextW(ed_url_, clip.c_str());
        }
    }

    CreateLabel(L"Filter:", 14, 44, 42, 18);
    cmb_filter_ = CreateWindowExW(
        0, WC_COMBOBOXW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        ScaleDpi(60, hwnd_), ScaleDpi(41, hwnd_), ScaleDpi(150, hwnd_), ScaleDpi(180, hwnd_),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_GRAB_FILTER)),
        GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(cmb_filter_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    const wchar_t* filters[] = {L"All Links", L"Compressed", L"Programs", L"Videos", L"Music", L"Documents", L"Images"};
    for (const auto* f : filters) {
        ::SendMessageW(cmb_filter_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(f));
    }
    ::SendMessageW(cmb_filter_, CB_SETCURSEL, 0, 0);

    CreateButton(L"Select All", 218, 41, 78, 22, IDC_GRAB_SEL_ALL);
    CreateButton(L"Select None", 302, 41, 82, 22, IDC_GRAB_SEL_NONE);
    lbl_status_ = CreateLabel(L"Enter a page URL and click Scan Page.", 392, 44, 212, 18, IDC_GRAB_STATUS);

    lv_links_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_GRAB_LIST);
    ListView_SetExtendedListViewStyle(
        lv_links_.hwnd(),
        LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES);
    lv_links_.SetFont(font_);
    lv_links_.MoveWindow(ScaleDpi(14, hwnd_), ScaleDpi(72, hwnd_), ScaleDpi(590, hwnd_), ScaleDpi(268, hwnd_));
    lv_links_.InsertColumn(0, L"File Name", ScaleDpi(190, hwnd_));
    lv_links_.InsertColumn(1, L"Category", ScaleDpi(92, hwnd_));
    lv_links_.InsertColumn(2, L"URL", ScaleDpi(286, hwnd_));

    CreateLabel(L"Save folder:", 14, 352, 84, 18);
    ed_dir_ = CreateEdit(utf8_to_wide(settings_.get("downloadDir").as_string()), 102, 349, 418, 22, IDC_GRAB_DIR);
    CreateButton(L"Browse...", 526, 349, 78, 22, IDC_GRAB_BROWSE);

    chk_start_ = CreateCheckBox(L"Start selected downloads immediately", 14, 384, 260, 20, IDC_GRAB_START, true);
    CreateButton(L"Download Selected", 386, 396, 128, 26, IDOK, true);
    CreateButton(L"Cancel", 520, 396, 84, 26, IDCANCEL);
}

void CSiteGrabberDialog::SyncVisibleSelections() {
    for (int row = 0; row < static_cast<int>(visible_indices_.size()); ++row) {
        size_t idx = visible_indices_[static_cast<size_t>(row)];
        if (idx < all_links_.size()) {
            all_links_[idx].selected = (ListView_GetCheckState(lv_links_.hwnd(), row) != FALSE);
        }
    }
}

void CSiteGrabberDialog::ApplyFilter() {
    SyncVisibleSelections();
    int sel = static_cast<int>(::SendMessageW(cmb_filter_, CB_GETCURSEL, 0, 0));
    std::string want;
    switch (sel) {
        case 1: want = "Compressed"; break;
        case 2: want = "Programs"; break;
        case 3: want = "Videos"; break;
        case 4: want = "Music"; break;
        case 5: want = "Documents"; break;
        case 6: want = "Images"; break;
        default: break;
    }

    lv_links_.DeleteAllItems();
    visible_indices_.clear();
    int row = 0;
    for (size_t i = 0; i < all_links_.size(); ++i) {
        const auto& item = all_links_[i];
        if (!want.empty() && item.link.category != want) continue;
        visible_indices_.push_back(i);
        int idx = lv_links_.InsertItem(row, utf8_to_wide(item.link.filename), -1, static_cast<LPARAM>(i));
        lv_links_.SetItemText(idx, 1, utf8_to_wide(item.link.category));
        lv_links_.SetItemText(idx, 2, utf8_to_wide(item.link.url));
        ListView_SetCheckState(lv_links_.hwnd(), idx, item.selected ? TRUE : FALSE);
        ++row;
    }
    ::SetWindowTextW(lbl_status_, (L"Showing " + std::to_wstring(visible_indices_.size()) +
                                   L" / " + std::to_wstring(all_links_.size()) + L" links").c_str());
}

void CSiteGrabberDialog::StartScan() {
    wchar_t buf[4096]{};
    ::GetWindowTextW(ed_url_, buf, 4096);
    std::string url = trim_ascii(wide_to_utf8(buf));
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) {
        MessageBoxW(hwnd_, L"Please enter an http:// or https:// webpage URL.", L"Site Grabber", MB_ICONWARNING | MB_OK);
        return;
    }
    ::EnableWindow(btn_scan_, FALSE);
    ::SetWindowTextW(lbl_status_, L"Scanning page...");

    HWND target = hwnd_;
    auto alive = alive_;
    std::thread([target, alive, url]() {
        auto* res = new SiteGrabAsyncResult();
        res->ok = engine::grab_site_links(url, res->links, res->err);
        if (!alive->load(std::memory_order_seq_cst) ||
            !::PostMessageW(target, WM_APP_GRAB_DONE, 0, reinterpret_cast<LPARAM>(res))) {
            delete res;
        }
    }).detach();
}

LRESULT CSiteGrabberDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_APP_GRAB_DONE) {
        auto* res = reinterpret_cast<SiteGrabAsyncResult*>(lp);
        ::EnableWindow(btn_scan_, TRUE);
        if (res) {
            if (!res->ok) {
                ::SetWindowTextW(lbl_status_, L"Scan failed");
                MessageBoxW(hwnd_, utf8_to_wide(res->err).c_str(), L"Site Grabber", MB_ICONERROR | MB_OK);
            } else {
                all_links_.clear();
                visible_indices_.clear();
                lv_links_.DeleteAllItems();
                for (auto& lk : res->links) {
                    GrabbedItem gi;
                    gi.link = std::move(lk);
                    // Pre-check downloadable non-HTML assets, or all if few
                    gi.selected = (gi.link.category != "Other");
                    all_links_.push_back(std::move(gi));
                }
                ApplyFilter();
            }
            delete res;
        }
        return 0;
    }
    return CDialog::WndProc(msg, wp, lp);
}

bool CSiteGrabberDialog::OnCommand(WORD id, WORD code, HWND) {
    if (id == IDC_GRAB_FILTER && code == CBN_SELCHANGE) {
        ApplyFilter();
        return true;
    }
    if (code != BN_CLICKED) return false;
    if (id == IDC_GRAB_SCAN) {
        StartScan();
        return true;
    }
    if (id == IDC_GRAB_SEL_ALL || id == IDC_GRAB_SEL_NONE) {
        BOOL check = (id == IDC_GRAB_SEL_ALL) ? TRUE : FALSE;
        for (int row = 0; row < static_cast<int>(visible_indices_.size()); ++row) {
            ListView_SetCheckState(lv_links_.hwnd(), row, check);
            all_links_[visible_indices_[static_cast<size_t>(row)]].selected = (check != FALSE);
        }
        return true;
    }
    if (id == IDC_GRAB_BROWSE) {
        wchar_t buf[MAX_PATH]{};
        ::GetWindowTextW(ed_dir_, buf, MAX_PATH);
        std::wstring picked = BrowseForFolderDialog(hwnd_, L"Select Download Folder", buf);
        if (!picked.empty()) ::SetWindowTextW(ed_dir_, picked.c_str());
        return true;
    }
    if (id == IDOK) {
        SyncVisibleSelections();
        out_.urls.clear();
        for (const auto& item : all_links_) {
            if (item.selected) out_.urls.push_back(item.link.url);
        }
        if (out_.urls.empty()) {
            MessageBoxW(hwnd_, L"Check at least one link in the list to download.", L"Site Grabber", MB_ICONWARNING | MB_OK);
            return true;
        }
        wchar_t dir_buf[MAX_PATH]{};
        ::GetWindowTextW(ed_dir_, dir_buf, MAX_PATH);
        out_.save_dir = wide_to_utf8(dir_buf);
        out_.start_immediate = (::SendMessageW(chk_start_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CBandwidthScheduleDialog ──────────────────────────────────────────────────

CBandwidthScheduleDialog::CBandwidthScheduleDialog(engine::DownloadEngine& engine) : engine_(engine) {}

void CBandwidthScheduleDialog::OnInitDialog() {
    auto settings = engine_.get_settings();
    bool enabled = false;
    std::string start = "09:00";
    std::string end = "18:00";
    uint64_t kbps = 1024;
    bool days[7] = {true, true, true, true, true, true, true};

    const auto& sched = settings.get("bandwidthSchedule");
    if (sched.is_array() && !sched.as_array().empty()) {
        enabled = true;
        const auto& e = sched.as_array()[0];
        if (e.contains("start")) start = e.get("start").as_string("09:00");
        if (e.contains("end")) end = e.get("end").as_string("18:00");
        if (e.contains("limitKbps") && e.get("limitKbps").is_number()) {
            kbps = e.get("limitKbps").as_uint64(1024);
        } else if (e.contains("limit") && e.get("limit").is_number()) {
            kbps = e.get("limit").as_uint64(0) / 1024ULL;
        }
        if (e.get("days").is_array()) {
            for (bool& d : days) d = false;
            for (const auto& dv : e.get("days").as_array()) {
                int idx = dv.is_int() ? static_cast<int>(dv.as_int(-1)) : -1;
                if (idx >= 0 && idx < 7) days[idx] = true;
            }
        }
    }

    chk_enable_ = CreateCheckBox(L"Enable daily bandwidth schedule rule", 16, 16, 300, 20, IDC_SCHED_ENABLE, enabled);

    CreateLabel(L"From (HH:MM):", 16, 52, 100, 18);
    ed_start_ = CreateEdit(utf8_to_wide(start), 124, 49, 80, 22, IDC_SCHED_START);
    CreateLabel(L"To (HH:MM):", 228, 52, 90, 18);
    ed_end_ = CreateEdit(utf8_to_wide(end), 322, 49, 80, 22, IDC_SCHED_END);

    CreateLabel(L"Speed limit (KB/s):", 16, 86, 108, 18);
    ed_kbps_ = CreateEdit(std::to_wstring(kbps), 124, 83, 100, 22, IDC_SCHED_KBPS, ES_NUMBER);
    CreateLabel(L"(0 = unlimited during window)", 232, 86, 190, 18);

    CreateGroupBox(L"Active days", 16, 120, 412, 82);
    const wchar_t* names[7] = {L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat"};
    for (int i = 0; i < 7; ++i) {
        int col = i % 4;
        int row = i / 4;
        chk_days_[i] = CreateCheckBox(names[i], 28 + col * 94, 144 + row * 26, 70, 20, IDC_SCHED_DAY_BASE + i, days[i]);
    }

    CreateButton(L"Save", 252, 222, 84, 26, IDOK, true);
    CreateButton(L"Cancel", 344, 222, 84, 26, IDCANCEL);
}

bool CBandwidthScheduleDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code != BN_CLICKED || id != IDOK) return false;

    bool enabled = (::SendMessageW(chk_enable_, BM_GETCHECK, 0, 0) == BST_CHECKED);
    JsonValue upd = JsonValue::object();
    JsonValue arr = JsonValue::array();

    if (enabled) {
        wchar_t s_buf[32]{}, e_buf[32]{}, k_buf[32]{};
        ::GetWindowTextW(ed_start_, s_buf, 32);
        ::GetWindowTextW(ed_end_, e_buf, 32);
        ::GetWindowTextW(ed_kbps_, k_buf, 32);

        std::string s_str = trim_ascii(wide_to_utf8(s_buf));
        std::string e_str = trim_ascii(wide_to_utf8(e_buf));
        int sh = 0, sm = 0, eh = 0, em = 0;
        if (std::sscanf(s_str.c_str(), "%d:%d", &sh, &sm) != 2 || sh < 0 || sh > 23 || sm < 0 || sm > 59 ||
            std::sscanf(e_str.c_str(), "%d:%d", &eh, &em) != 2 || eh < 0 || eh > 23 || em < 0 || em > 59) {
            MessageBoxW(hwnd_, L"Enter valid 24-hour times in HH:MM format (e.g. 09:00 and 18:00).",
                        L"Bandwidth Schedule", MB_ICONWARNING | MB_OK);
            return true;
        }

        JsonValue days = JsonValue::array();
        for (int i = 0; i < 7; ++i) {
            if (::SendMessageW(chk_days_[i], BM_GETCHECK, 0, 0) == BST_CHECKED) {
                days.push_back(JsonValue(static_cast<int64_t>(i)));
            }
        }
        if (days.as_array().empty()) {
            MessageBoxW(hwnd_, L"Select at least one weekday.", L"Bandwidth Schedule", MB_ICONWARNING | MB_OK);
            return true;
        }

        uint64_t kbps = std::strtoull(wide_to_utf8(k_buf).c_str(), nullptr, 10);
        JsonValue rule = JsonValue::object();
        rule.set("start", s_str);
        rule.set("end", e_str);
        rule.set("limitKbps", kbps);
        rule.set("unlimited", kbps == 0);
        rule.set("days", std::move(days));
        arr.push_back(std::move(rule));
    }

    upd.set("bandwidthSchedule", std::move(arr));
    engine_.update_settings(upd);
    saved_ = true;
    EndDialog(IDOK);
    return true;
}

// ── CVerifyHashDialog ─────────────────────────────────────────────────────────

CVerifyHashDialog::CVerifyHashDialog(std::wstring initial_path) : initial_path_(std::move(initial_path)) {}

void CVerifyHashDialog::OnInitDialog() {
    CreateLabel(L"File path:", 16, 18, 110, 18);
    ed_file_ = CreateEdit(initial_path_, 132, 15, 272, 22, IDC_HASH_FILE);
    CreateButton(L"Browse...", 410, 15, 76, 22, IDC_HASH_BROWSE);

    CreateLabel(L"Expected SHA-256:", 16, 52, 110, 18);
    ed_expected_ = CreateEdit(L"", 132, 49, 354, 22, IDC_HASH_EXPECTED);

    CreateLabel(L"Computed SHA-256:", 16, 86, 110, 18);
    ed_computed_ = CreateEdit(L"", 132, 83, 354, 22, IDC_HASH_COMPUTED, ES_READONLY);

    lbl_result_ = CreateLabel(L"Select a file and click Compute SHA-256.", 132, 118, 354, 22, IDC_HASH_STATUS);

    CreateButton(L"Compute SHA-256", 16, 156, 130, 26, IDC_HASH_COMPUTE, true);
    CreateButton(L"Close", 406, 156, 80, 26, IDCANCEL);
}

bool CVerifyHashDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code != BN_CLICKED) return false;
    if (id == IDC_HASH_BROWSE) {
        std::wstring picked = BrowseForOpenFileDialog(hwnd_, L"Select File to Verify", L"All Files (*.*)\0*.*\0");
        if (!picked.empty()) ::SetWindowTextW(ed_file_, picked.c_str());
        return true;
    }
    if (id == IDC_HASH_COMPUTE) {
        wchar_t path_buf[MAX_PATH]{};
        ::GetWindowTextW(ed_file_, path_buf, MAX_PATH);
        std::wstring path(path_buf);
        if (path.empty()) {
            ::SetWindowTextW(lbl_result_, L"Please choose a file first.");
            return true;
        }
        std::string err;
        auto digest = engine::sha256_file(path, &err);
        if (!digest) {
            ::SetWindowTextW(ed_computed_, L"");
            ::SetWindowTextW(lbl_result_, (L"Error: " + utf8_to_wide(err)).c_str());
            return true;
        }
        ::SetWindowTextW(ed_computed_, utf8_to_wide(*digest).c_str());

        wchar_t exp_buf[256]{};
        ::GetWindowTextW(ed_expected_, exp_buf, 256);
        std::string exp = to_lower_ascii(trim_ascii(wide_to_utf8(exp_buf)));
        if (exp.empty()) {
            ::SetWindowTextW(lbl_result_, L"SHA-256 computed (no expected hash provided).");
        } else if (exp == *digest) {
            ::SetWindowTextW(lbl_result_, L"MATCH: File SHA-256 matches the expected digest.");
        } else {
            ::SetWindowTextW(lbl_result_, L"MISMATCH: Computed SHA-256 does not match expected value.");
        }
        return true;
    }
    return false;
}

// ── CConfirmDeleteDialog ──────────────────────────────────────────────────────

CConfirmDeleteDialog::CConfirmDeleteDialog(std::wstring prompt, bool allow_delete_file)
    : prompt_(std::move(prompt)), allow_delete_file_(allow_delete_file) {}

void CConfirmDeleteDialog::OnInitDialog() {
    CreateLabel(prompt_, 16, 18, 376, 36);
    chk_delete_file_ = CreateCheckBox(L"Also delete downloaded file(s) from disk", 16, 62, 340, 20, IDC_DEL_CHK_FILE, false);
    ::EnableWindow(chk_delete_file_, allow_delete_file_ ? TRUE : FALSE);
    CreateButton(L"Delete", 224, 96, 80, 26, IDOK);
    CreateButton(L"Cancel", 312, 96, 80, 26, IDCANCEL, true);
}

bool CConfirmDeleteDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code == BN_CLICKED && id == IDOK) {
        delete_files_ = allow_delete_file_ && (::SendMessageW(chk_delete_file_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CSpeedLimitDialog ─────────────────────────────────────────────────────────

CSpeedLimitDialog::CSpeedLimitDialog(uint64_t current_bytes_per_sec)
    : current_bps_(current_bytes_per_sec), result_bps_(current_bytes_per_sec) {}

void CSpeedLimitDialog::OnInitDialog() {
    CreateLabel(L"Global speed limit in KB/s (enter 0 for unlimited):", 16, 16, 300, 18);
    ed_kbps_ = CreateEdit(std::to_wstring(current_bps_ / 1024ULL), 16, 42, 160, 22, IDC_SPD_KBPS, ES_NUMBER);
    CreateButton(L"Apply", 156, 78, 76, 26, IDOK, true);
    CreateButton(L"Cancel", 240, 78, 76, 26, IDCANCEL);
}

bool CSpeedLimitDialog::OnCommand(WORD id, WORD code, HWND) {
    if (code == BN_CLICKED && id == IDOK) {
        wchar_t buf[64]{};
        ::GetWindowTextW(ed_kbps_, buf, 64);
        uint64_t kbps = std::strtoull(wide_to_utf8(buf).c_str(), nullptr, 10);
        result_bps_ = kbps * 1024ULL;
        EndDialog(IDOK);
        return true;
    }
    return false;
}

// ── CAboutDialog ──────────────────────────────────────────────────────────────

void CAboutDialog::OnInitDialog() {
    HICON icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_APP_ICON));
    if (icon) {
        HWND st = CreateWindowExW(0, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE | SS_ICON,
                                  ScaleDpi(18, hwnd_), ScaleDpi(18, hwnd_), ScaleDpi(48, hwnd_), ScaleDpi(48, hwnd_),
                                  hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
        ::SendMessageW(st, STM_SETICON, reinterpret_cast<WPARAM>(icon), 0);
    }
    HWND title = CreateLabel(L"Syntax Downloader", 80, 18, 300, 22);
    ::SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(bold_font_), TRUE);
    CreateLabel(L"Version " + utf8_to_wide(engine::kAppVersion), 80, 40, 300, 18);
    CreateLabel(
        L"A native Windows download manager with parallel segmented transfers, "
        L"global speed limiting, scheduled downloads, SHA-256 verification, and browser extension bridge.",
        18, 76, 384, 48);
    CreateGroupBox(L"Architecture", 18, 130, 384, 72);
    CreateLabel(L"Engine & Sockets:   C++20 / Winsock2 / SChannel TLS / SHA-256", 30, 152, 360, 18);
    CreateLabel(L"OS & UI Rendering:  Win32 File I/O, Tray, Registry, MFC-style Controls", 30, 174, 360, 18);
    CreateButton(L"OK", 322, 214, 80, 26, IDOK, true);
}

} // namespace sdl::ui
