#define NOMINMAX
#include "ui/main_frame.hpp"
#include "core/utf8.hpp"
#include "engine/url_tools.hpp"
#include "ui/dialogs.hpp"
#include "win32/win32_file.hpp"

#include <ole2.h>
#include <shellapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <thread>

namespace sdl::ui {

namespace {
constexpr UINT WM_APP_DRAIN_EVENTS = WM_APP + 200;
constexpr UINT_PTR kSpeedTimerId = 1;
constexpr UINT_PTR kAutoUpdateTimerId = 2;
constexpr UINT_PTR kPeriodicUpdateTimerId = 3;
constexpr UINT kPeriodicUpdateIntervalMs = 4U * 60U * 60U * 1000U;

// Menu & Toolbar Command IDs
constexpr WORD IDM_ADD_DOWNLOAD = 1001;
constexpr WORD IDM_SCHEDULE_DOWNLOAD = 1002;
constexpr WORD IDM_START_QUEUE = 1003;
constexpr WORD IDM_STOP_QUEUE = 1004;
constexpr WORD IDM_EXIT = 1005;

constexpr WORD IDM_OPEN_DEFAULT_FOLDER = 1010;
constexpr WORD IDM_IMPORT_HISTORY = 1011;
constexpr WORD IDM_EXPORT_HISTORY = 1012;
constexpr WORD IDM_EXTENSION = 1013;

constexpr WORD IDM_RESUME_SEL = 1020;
constexpr WORD IDM_STOP_SEL = 1021;
constexpr WORD IDM_DELETE_SEL = 1022;
constexpr WORD IDM_OPEN_FILE = 1023;
constexpr WORD IDM_OPEN_FOLDER = 1024;
constexpr WORD IDM_SELECT_ALL = 1025;
constexpr WORD IDM_COPY_URL = 1026;
constexpr WORD IDM_PROPERTIES = 1027;

constexpr WORD IDM_VIEW_ALL = 1030;
constexpr WORD IDM_VIEW_UNFINISHED = 1031;
constexpr WORD IDM_VIEW_FINISHED = 1032;
constexpr WORD IDM_VIEW_SCHEDULED = 1033;
constexpr WORD IDM_VIEW_TOGGLE_TREE = 1034;
constexpr WORD IDM_VIEW_TOGGLE_GRAPH = 1035;
constexpr WORD IDM_VIEW_REFRESH = 1036;

constexpr WORD IDM_OPTIONS = 1040;
constexpr WORD IDM_CHECK_UPDATES = 1041;
constexpr WORD IDM_ABOUT = 1042;
constexpr WORD IDM_PRIVACY = 1043;

constexpr WORD IDM_ADD_BATCH = 1050;
constexpr WORD IDM_SITE_GRABBER = 1051;
constexpr WORD IDM_VERIFY_CHECKSUM = 1052;
constexpr WORD IDM_CLEAR_COMPLETED = 1053;
constexpr WORD IDM_BANDWIDTH_SCHED = 1054;
constexpr WORD IDM_SPEED_UNLIMITED = 1060;
constexpr WORD IDM_SPEED_512K = 1061;
constexpr WORD IDM_SPEED_1M = 1062;
constexpr WORD IDM_SPEED_2M = 1063;
constexpr WORD IDM_SPEED_5M = 1064;
constexpr WORD IDM_SPEED_10M = 1065;
constexpr WORD IDM_SPEED_CUSTOM = 1066;

constexpr WORD IDM_THEME_LIGHT = 1070;
constexpr WORD IDM_THEME_DARK = 1071;
constexpr WORD IDM_THEME_OCEAN = 1072;
constexpr WORD IDM_THEME_EMERALD = 1073;

constexpr WORD IDM_MANAGE_QUEUES = 1080;
constexpr WORD IDM_REFRESH_URL = 1081;
constexpr WORD IDM_SHOW_PROGRESS = 1082;
constexpr WORD IDM_VIEW_DROP_BASKET = 1083;
constexpr WORD IDM_IMPORT_URLS = 1084;
constexpr WORD IDM_EXPORT_URLS = 1085;
constexpr WORD IDM_MOVE_QUEUE_BASE = 1100; // 1100..1131 dynamic move-to-queue items

constexpr UINT WM_APP_DROPPED_URLS = WM_APP + 201;

class CUrlDropTarget final : public IDropTarget {
public:
    using TextDropFn = std::function<void(const std::string&)>;
    using FileDropFn = std::function<void(HDROP)>;

    CUrlDropTarget(TextDropFn on_text, FileDropFn on_files)
        : on_text_(std::move(on_text)), on_files_(std::move(on_files)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IDropTarget) {
            *ppv = static_cast<IDropTarget*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(--refs_);
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* pDataObj, DWORD, POINTL, DWORD* pdwEffect) override {
        can_accept_ = CanAccept(pDataObj);
        if (pdwEffect) *pdwEffect = can_accept_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* pdwEffect) override {
        if (pdwEffect) *pdwEffect = can_accept_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        can_accept_ = false;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* pDataObj, DWORD, POINTL, DWORD* pdwEffect) override {
        can_accept_ = false;
        if (!pDataObj) {
            if (pdwEffect) *pdwEffect = DROPEFFECT_NONE;
            return E_INVALIDARG;
        }
        FORMATETC fmt_u{CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        STGMEDIUM stg{};
        if (SUCCEEDED(pDataObj->GetData(&fmt_u, &stg))) {
            if (void* ptr = GlobalLock(stg.hGlobal)) {
                std::wstring txt(static_cast<const wchar_t*>(ptr));
                GlobalUnlock(stg.hGlobal);
                on_text_(sdl::wide_to_utf8(txt));
            }
            ReleaseStgMedium(&stg);
            if (pdwEffect) *pdwEffect = DROPEFFECT_COPY;
            return S_OK;
        }
        FORMATETC fmt_h{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        if (SUCCEEDED(pDataObj->GetData(&fmt_h, &stg))) {
            on_files_(reinterpret_cast<HDROP>(stg.hGlobal));
            ReleaseStgMedium(&stg);
            if (pdwEffect) *pdwEffect = DROPEFFECT_COPY;
            return S_OK;
        }
        if (pdwEffect) *pdwEffect = DROPEFFECT_NONE;
        return S_OK;
    }

private:
    bool CanAccept(IDataObject* obj) const {
        if (!obj) return false;
        FORMATETC fmt_u{CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        FORMATETC fmt_h{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        return obj->QueryGetData(&fmt_u) == S_OK || obj->QueryGetData(&fmt_h) == S_OK;
    }

    std::atomic<ULONG> refs_{1};
    bool can_accept_ = false;
    TextDropFn on_text_;
    FileDropFn on_files_;
};

constexpr int IDC_TOOLBAR = 2001;
constexpr int IDC_SEARCH = 2002;
constexpr int IDC_TREE = 2003;
constexpr int IDC_LIST = 2004;
constexpr int IDC_GRAPH = 2005;
constexpr int IDC_STATUSBAR = 2006;

std::wstring FormatStatusText(const engine::Download& dl) {
    int pct = static_cast<int>(std::clamp(std::lround(dl.progress), 0L, 100L));
    if (dl.status == "complete") return L"Complete (100%)";
    if (dl.status == "downloading") {
        std::string stage = dl.stage.empty() ? "Downloading" : dl.stage;
        return utf8_to_wide(stage + " (" + std::to_string(pct) + "%)");
    }
    if (dl.status == "queued") return L"Queued";
    if (dl.status == "paused") return utf8_to_wide("Paused (" + std::to_string(pct) + "%)");
    if (dl.status == "error") {
        if (dl.error && !dl.error->empty()) return utf8_to_wide("Error: " + *dl.error);
        return L"Error";
    }
    if (dl.status == "scheduled") return L"Scheduled";
    if (dl.status == "cancelled") return L"Stopped";
    return utf8_to_wide(dl.status);
}

std::wstring FormatSizeText(const engine::Download& dl) {
    if (dl.total_size > 0) return utf8_to_wide(format_bytes(dl.total_size));
    if (dl.downloaded_size > 0) return utf8_to_wide(format_bytes(dl.downloaded_size));
    return L"";
}

std::wstring FormatEtaText(const engine::Download& dl) {
    if (dl.status == "queued") return L"Waiting";
    if (dl.status != "downloading") return L"";
    if (dl.total_size == 0 || dl.total_size <= dl.downloaded_size) return L"";
    if (dl.speed == 0) return L"--:--:--";
    return utf8_to_wide(format_eta(dl.total_size - dl.downloaded_size, dl.speed));
}
} // namespace

CMainFrame::CMainFrame(engine::DownloadEngine& engine) : engine_(engine) {}

CMainFrame::~CMainFrame() {
    clipboard_.detach();
    tray_.destroy();
    if (tb_iml_) ImageList_Destroy(tb_iml_);
    if (cat_iml_) ImageList_Destroy(cat_iml_);
    if (ui_font_) DeleteObject(ui_font_);
    if (bold_font_) DeleteObject(bold_font_);
    if (frame_brush_) DeleteObject(frame_brush_);
    if (panel_brush_) DeleteObject(panel_brush_);
    if (list_brush_) DeleteObject(list_brush_);
}

bool CMainFrame::CreateMainWindow(HINSTANCE inst, bool start_minimized) {
    JsonValue init_settings = engine_.get_settings();
    int win_w = std::clamp(static_cast<int>(init_settings.get("windowWidth").as_int(1100)), 800, 3840);
    int win_h = std::clamp(static_cast<int>(init_settings.get("windowHeight").as_int(720)), 500, 2160);
    show_tree_ = init_settings.get("showTree").as_bool(true);
    show_graph_ = init_settings.get("showGraph").as_bool(true);
    show_drop_basket_ = init_settings.get("showDropBasket").as_bool(false);
    std::string init_theme = init_settings.get("theme").as_string("light");

    BuildMenuBar();
    if (!CreateFrame(inst, L"SyntaxDownloaderMainFrame", L"Syntax Downloader", win_w, win_h, menubar_)) {
        return false;
    }
    BuildAccelerators();
    drop_basket_.CreateBasket(
        hwnd_, inst, theme_,
        [this](std::vector<std::string> urls) {
            auto* heap = new std::vector<std::string>(std::move(urls));
            if (!::PostMessageW(hwnd_, WM_APP_DROPPED_URLS, 0, reinterpret_cast<LPARAM>(heap))) {
                delete heap;
            }
        },
        [this]() { RestoreAndFocus(); });
    drop_basket_.SetVisible(show_drop_basket_);
    ApplyTheme(init_theme, false);

    HICON icon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!icon) icon = LoadIconW(nullptr, IDI_APPLICATION);
    tray_.create(hwnd_, icon, L"Syntax Downloader");

    clipboard_.attach(hwnd_);

    engine::EngineCallbacks cbs;
    cbs.on_new = [this](const engine::Download& d) {
        EnqueueEvent(UiEvent{UiEvent::Type::New, d});
    };
    cbs.on_progress = [this](const engine::Download& d) {
        EnqueueEvent(UiEvent{UiEvent::Type::Progress, d});
    };
    cbs.on_complete = [this](const engine::Download& d) {
        EnqueueEvent(UiEvent{UiEvent::Type::Complete, d});
    };
    cbs.on_error = [this](const engine::Download& d) {
        EnqueueEvent(UiEvent{UiEvent::Type::Error, d});
    };
    cbs.on_paused = [this](const engine::Download& d) {
        EnqueueEvent(UiEvent{UiEvent::Type::Paused, d});
    };
    cbs.on_resumed = [this](const std::string& id, const std::string& status) {
        engine::Download d;
        d.id = id;
        d.status = status;
        EnqueueEvent(UiEvent{UiEvent::Type::Resumed, std::move(d)});
    };
    cbs.on_cancelled = [this](const engine::Download& d) {
        EnqueueEvent(UiEvent{UiEvent::Type::Cancelled, d});
    };
    cbs.on_speed = [this](uint64_t spd, size_t act, uint64_t) {
        UiEvent e;
        e.type = UiEvent::Type::Speed;
        e.speed = spd;
        e.active_count = act;
        EnqueueEvent(std::move(e));
    };
    cbs.on_focus_requested = [this]() {
        EnqueueEvent(UiEvent{UiEvent::Type::Focus});
    };
    engine_.set_callbacks(std::move(cbs));
    engine_.start_background_services();

    RefreshAllViews();

    SetTimer(kSpeedTimerId, 1000);
    if (engine_.get_settings().get("autoCheckUpdates").as_bool(true)) {
        SetTimer(kAutoUpdateTimerId, 2500);
        SetTimer(kPeriodicUpdateTimerId, kPeriodicUpdateIntervalMs);
    }

    if (start_minimized) {
        ShowWindow(SW_HIDE);
    } else {
        ShowWindow(SW_SHOW);
        UpdateWindow(hwnd_);
    }
    return true;
}

void CMainFrame::BuildMenuBar() {
    menubar_ = CreateMenu();

    HMENU m_tasks = CreatePopupMenu();
    AppendMenuW(m_tasks, MF_STRING, IDM_ADD_DOWNLOAD, L"&Add new download...\tCtrl+N");
    AppendMenuW(m_tasks, MF_STRING, IDM_ADD_BATCH, L"Add &batch download...\tCtrl+B");
    AppendMenuW(m_tasks, MF_STRING, IDM_SITE_GRABBER, L"Site &grabber...\tCtrl+G");
    AppendMenuW(m_tasks, MF_STRING, IDM_SCHEDULE_DOWNLOAD, L"&Schedule download...");
    AppendMenuW(m_tasks, MF_STRING, IDM_MANAGE_QUEUES, L"&Manage queues...");
    AppendMenuW(m_tasks, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_tasks, MF_STRING, IDM_START_QUEUE, L"S&tart queue");
    AppendMenuW(m_tasks, MF_STRING, IDM_STOP_QUEUE, L"St&op queue");
    AppendMenuW(m_tasks, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_tasks, MF_STRING, IDM_EXIT, L"E&xit");

    HMENU m_file = CreatePopupMenu();
    AppendMenuW(m_file, MF_STRING, IDM_OPEN_DEFAULT_FOLDER, L"&Open download folder");
    AppendMenuW(m_file, MF_STRING, IDM_VERIFY_CHECKSUM, L"&Verify file checksum...");
    AppendMenuW(m_file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_file, MF_STRING, IDM_IMPORT_HISTORY, L"&Import downloads (JSON)...");
    AppendMenuW(m_file, MF_STRING, IDM_EXPORT_HISTORY, L"&Export downloads (JSON)...");
    AppendMenuW(m_file, MF_STRING, IDM_IMPORT_URLS, L"Import URL list (.txt/.ef2)...");
    AppendMenuW(m_file, MF_STRING, IDM_EXPORT_URLS, L"Export URL list (.txt/.ef2)...");
    AppendMenuW(m_file, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_file, MF_STRING, IDM_EXTENSION, L"&Browser extension...");

    HMENU m_downloads = CreatePopupMenu();
    AppendMenuW(m_downloads, MF_STRING, IDM_RESUME_SEL, L"&Resume");
    AppendMenuW(m_downloads, MF_STRING, IDM_STOP_SEL, L"&Stop");
    AppendMenuW(m_downloads, MF_STRING, IDM_DELETE_SEL, L"&Delete\tDel");
    AppendMenuW(m_downloads, MF_STRING, IDM_CLEAR_COMPLETED, L"Clear &completed");
    AppendMenuW(m_downloads, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_downloads, MF_STRING, IDM_SHOW_PROGRESS, L"Show &progress window");
    AppendMenuW(m_downloads, MF_STRING, IDM_REFRESH_URL, L"Refresh download &address...");
    AppendMenuW(m_downloads, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_downloads, MF_STRING, IDM_OPEN_FILE, L"&Open file\tEnter");
    AppendMenuW(m_downloads, MF_STRING, IDM_OPEN_FOLDER, L"Open &folder");
    AppendMenuW(m_downloads, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_downloads, MF_STRING, IDM_SELECT_ALL, L"Select &all\tCtrl+A");

    theme_menu_ = CreatePopupMenu();
    AppendMenuW(theme_menu_, MF_STRING, IDM_THEME_LIGHT, L"&Classic Light");
    AppendMenuW(theme_menu_, MF_STRING, IDM_THEME_DARK, L"&Dark Mode");
    AppendMenuW(theme_menu_, MF_STRING, IDM_THEME_OCEAN, L"&IDM Midnight Ocean");
    AppendMenuW(theme_menu_, MF_STRING, IDM_THEME_EMERALD, L"&Emerald Slate");

    HMENU m_view = CreatePopupMenu();
    AppendMenuW(m_view, MF_STRING, IDM_VIEW_ALL, L"&All downloads");
    AppendMenuW(m_view, MF_STRING, IDM_VIEW_UNFINISHED, L"&Unfinished");
    AppendMenuW(m_view, MF_STRING, IDM_VIEW_FINISHED, L"&Finished");
    AppendMenuW(m_view, MF_STRING, IDM_VIEW_SCHEDULED, L"&Scheduled");
    AppendMenuW(m_view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_view, MF_POPUP, reinterpret_cast<UINT_PTR>(theme_menu_), L"&Theme");
    AppendMenuW(m_view, MF_STRING | (show_tree_ ? MF_CHECKED : MF_UNCHECKED), IDM_VIEW_TOGGLE_TREE, L"&Categories panel");
    AppendMenuW(m_view, MF_STRING | (show_graph_ ? MF_CHECKED : MF_UNCHECKED), IDM_VIEW_TOGGLE_GRAPH, L"Speed &graph");
    AppendMenuW(m_view, MF_STRING | (show_drop_basket_ ? MF_CHECKED : MF_UNCHECKED), IDM_VIEW_DROP_BASKET, L"Floating &drop basket");
    AppendMenuW(m_view, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_view, MF_STRING, IDM_VIEW_REFRESH, L"&Refresh\tF5");

    speed_menu_ = CreatePopupMenu();
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_UNLIMITED, L"&Unlimited");
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_512K, L"&512 KB/s");
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_1M, L"&1 MB/s");
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_2M, L"&2 MB/s");
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_5M, L"&5 MB/s");
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_10M, L"1&0 MB/s");
    AppendMenuW(speed_menu_, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(speed_menu_, MF_STRING, IDM_SPEED_CUSTOM, L"&Custom...");

    HMENU m_options = CreatePopupMenu();
    AppendMenuW(m_options, MF_STRING, IDM_OPTIONS, L"&Options...");
    AppendMenuW(m_options, MF_POPUP, reinterpret_cast<UINT_PTR>(speed_menu_), L"&Speed limit");
    AppendMenuW(m_options, MF_STRING, IDM_BANDWIDTH_SCHED, L"&Bandwidth schedule...");
    AppendMenuW(m_options, MF_STRING, IDM_EXTENSION, L"&Browser extension...");
    AppendMenuW(m_options, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m_options, MF_STRING, IDM_CHECK_UPDATES, L"Check for &updates...");

    HMENU m_help = CreatePopupMenu();
    AppendMenuW(m_help, MF_STRING, IDM_ABOUT, L"&About Syntax Downloader...");
    AppendMenuW(m_help, MF_STRING, IDM_PRIVACY, L"&Privacy policy");

    AppendMenuW(menubar_, MF_POPUP, reinterpret_cast<UINT_PTR>(m_tasks), L"&Tasks");
    AppendMenuW(menubar_, MF_POPUP, reinterpret_cast<UINT_PTR>(m_file), L"&File");
    AppendMenuW(menubar_, MF_POPUP, reinterpret_cast<UINT_PTR>(m_downloads), L"&Downloads");
    AppendMenuW(menubar_, MF_POPUP, reinterpret_cast<UINT_PTR>(m_view), L"&View");
    AppendMenuW(menubar_, MF_POPUP, reinterpret_cast<UINT_PTR>(m_options), L"&Options");
    AppendMenuW(menubar_, MF_POPUP, reinterpret_cast<UINT_PTR>(m_help), L"&Help");
}

void CMainFrame::BuildAccelerators() {
    ACCEL accels[] = {
        {FCONTROL | FVIRTKEY, 'N', IDM_ADD_DOWNLOAD},
        {FCONTROL | FVIRTKEY, 'B', IDM_ADD_BATCH},
        {FCONTROL | FVIRTKEY, 'G', IDM_SITE_GRABBER},
        {FCONTROL | FVIRTKEY, 'A', IDM_SELECT_ALL},
        {FVIRTKEY, VK_F5, IDM_VIEW_REFRESH},
        {FVIRTKEY, VK_DELETE, IDM_DELETE_SEL},
        {FVIRTKEY, VK_RETURN, IDM_OPEN_FILE}
    };
    SetAccelTable(CreateAcceleratorTableW(accels, static_cast<int>(std::size(accels))));
}

void CMainFrame::OnCreate() {
    ui_font_ = CreateUiFont(9, false);
    bold_font_ = CreateUiFont(9, true);
    int logical_tree_w = std::clamp(static_cast<int>(engine_.get_settings().get("treeWidth").as_int(210)), 140, 480);
    tree_width_ = ScaleDpi(logical_tree_w, hwnd_);

    BuildToolbar();
    BuildTreeView();
    BuildListView();
    BuildBottomPanel();

    statusbar_.Create(hwnd_, GetModuleHandleW(nullptr), IDC_STATUSBAR);
    statusbar_.SetFont(ui_font_);

    auto* dt = new CUrlDropTarget(
        [this](const std::string& txt) {
            auto* urls = new std::vector<std::string>(engine::parse_batch_urls(txt, 100));
            if (!::PostMessageW(hwnd_, WM_APP_DROPPED_URLS, 0, reinterpret_cast<LPARAM>(urls))) {
                delete urls;
            }
        },
        [this](HDROP hdrop) {
            HandleDroppedFiles(hdrop);
        });
    if (SUCCEEDED(RegisterDragDrop(hwnd_, dt))) {
        drop_target_ = dt;
    } else {
        dt->Release();
        DragAcceptFiles(hwnd_, TRUE);
    }

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    LayoutControls(rc.right - rc.left, rc.bottom - rc.top);
}

void CMainFrame::BuildToolbar() {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    toolbar_.Create(hwnd_, inst, IDC_TOOLBAR);
    tb_iml_ = CreateToolbarImageList(ScaleDpi(16, hwnd_));
    toolbar_.SetImageList(tb_iml_);
    toolbar_.SetFont(ui_font_);

    toolbar_.AddButton(IDM_ADD_DOWNLOAD, 0, L"Add URL", L"Add URL (Ctrl+N)");
    toolbar_.AddButton(IDM_START_QUEUE, 1, L"Start Queue", L"Start Queue");
    toolbar_.AddButton(IDM_STOP_QUEUE, 2, L"Stop Queue", L"Stop Queue");
    toolbar_.AddButton(IDM_SCHEDULE_DOWNLOAD, 3, L"Schedule", L"Schedule Download");
    toolbar_.AddSeparator(10);
    toolbar_.AddButton(IDM_OPEN_DEFAULT_FOLDER, 4, L"Open Folder", L"Open Download Folder");
    toolbar_.AddButton(IDM_EXTENSION, 5, L"Extension", L"Browser Extension");
    toolbar_.AddButton(IDM_OPTIONS, 6, L"Options", L"Options");
    toolbar_.AutoSize();

    search_edit_ = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | ES_AUTOHSCROLL,
        0, 0, 180, 22, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SEARCH)), inst, nullptr);
    ::SendMessageW(search_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
    ::SendMessageW(search_edit_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Search downloads"));
}

void CMainFrame::BuildTreeView() {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    tree_.Create(hwnd_, inst, IDC_TREE);
    tree_.SetFont(ui_font_);
    cat_iml_ = CreateCategoryImageList(ScaleDpi(16, hwnd_));
    tree_.SetImageList(cat_iml_);

    ti_all_ = tree_.InsertItem(L"All Downloads", 0, 0, TVI_ROOT, static_cast<LPARAM>(ViewFilter::All));
    ti_unfinished_ = tree_.InsertItem(L"Unfinished", 1, 1, TVI_ROOT, static_cast<LPARAM>(ViewFilter::Unfinished));
    ti_finished_ = tree_.InsertItem(L"Finished", 2, 2, TVI_ROOT, static_cast<LPARAM>(ViewFilter::Completed));
    ti_scheduled_ = tree_.InsertItem(L"Scheduled", 3, 3, TVI_ROOT, static_cast<LPARAM>(ViewFilter::Scheduled));

    ti_queues_ = tree_.InsertItem(L"Queues", 4, 4, TVI_ROOT, -1);
    RebuildQueueTreeNodes();

    ti_categories_ = tree_.InsertItem(L"Categories", 0, 0, TVI_ROOT, static_cast<LPARAM>(ViewFilter::All));
    ti_videos_ = tree_.InsertItem(L"Video", 5, 5, ti_categories_, static_cast<LPARAM>(ViewFilter::CatVideos));
    ti_music_ = tree_.InsertItem(L"Music", 6, 6, ti_categories_, static_cast<LPARAM>(ViewFilter::CatMusic));
    ti_docs_ = tree_.InsertItem(L"Documents", 7, 7, ti_categories_, static_cast<LPARAM>(ViewFilter::CatDocuments));
    ti_programs_ = tree_.InsertItem(L"Programs", 8, 8, ti_categories_, static_cast<LPARAM>(ViewFilter::CatPrograms));
    ti_compressed_ = tree_.InsertItem(L"Compressed", 9, 9, ti_categories_, static_cast<LPARAM>(ViewFilter::CatCompressed));
    ti_images_ = tree_.InsertItem(L"Images", 10, 10, ti_categories_, static_cast<LPARAM>(ViewFilter::CatImages));
    ti_other_ = tree_.InsertItem(L"Other", 11, 11, ti_categories_, static_cast<LPARAM>(ViewFilter::CatOther));

    tree_.Expand(ti_queues_);
    tree_.Expand(ti_categories_);
    tree_.SelectItem(ti_all_);
}

void CMainFrame::BuildListView() {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    list_.Create(hwnd_, inst, IDC_LIST);
    list_.SetFont(ui_font_);
    list_.SetImageList(cat_iml_);

    list_.InsertColumn(0, L"File Name", ScaleDpi(200, hwnd_));
    list_.InsertColumn(1, L"Status", ScaleDpi(170, hwnd_));
    list_.InsertColumn(2, L"Size", ScaleDpi(75, hwnd_), LVCFMT_RIGHT);
    list_.InsertColumn(3, L"Speed", ScaleDpi(80, hwnd_), LVCFMT_RIGHT);
    list_.InsertColumn(4, L"Time left", ScaleDpi(75, hwnd_), LVCFMT_CENTER);
    list_.InsertColumn(5, L"Description", ScaleDpi(140, hwnd_));
    list_.InsertColumn(6, L"Date added", ScaleDpi(120, hwnd_));
    list_.SetSortArrow(static_cast<int>(sort_col_), sort_dir_);
}

void CMainFrame::BuildBottomPanel() {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    speed_graph_.Create(hwnd_, inst, IDC_GRAPH);

    stats_box_ = CreateWindowExW(0, L"BUTTON", L"Queue Status",
                                 WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                 0, 0, 100, 100, hwnd_, nullptr, inst, nullptr);
    ::SendMessageW(stats_box_, WM_SETFONT, reinterpret_cast<WPARAM>(bold_font_), TRUE);

    auto make_lbl = [&](const wchar_t* text) {
        HWND h = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 0, 0, 100, 18, hwnd_, nullptr, inst, nullptr);
        ::SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(ui_font_), TRUE);
        return h;
    };
    lbl_stats_title_ = make_lbl(L"Speed: 0 KB/s");
    ::SendMessageW(lbl_stats_title_, WM_SETFONT, reinterpret_cast<WPARAM>(bold_font_), TRUE);
    lbl_active_ = make_lbl(L"Active downloads: 0");
    lbl_waiting_ = make_lbl(L"Waiting: 0");
    lbl_completed_ = make_lbl(L"Completed: 0");
    lbl_total_ = make_lbl(L"Total: 0");
}

void CMainFrame::LayoutControls(int width, int height) {
    if (width <= 0 || height <= 0) return;

    int pad = ScaleDpi(4, hwnd_);
    int tb_h = ScaleDpi(30, hwnd_);
    int search_w = ScaleDpi(190, hwnd_);
    int search_h = ScaleDpi(22, hwnd_);
    int search_x = std::max(ScaleDpi(480, hwnd_), width - search_w - ScaleDpi(10, hwnd_));
    int search_y = std::max(2, (tb_h - search_h) / 2);

    toolbar_.MoveWindow(0, 0, std::max(100, search_x - pad), tb_h, true);
    if (search_edit_) {
        ::MoveWindow(search_edit_, search_x, search_y, search_w, search_h, TRUE);
    }

    ::SendMessageW(statusbar_.hwnd(), WM_SIZE, 0, 0);
    RECT sb_rc{};
    GetWindowRect(statusbar_.hwnd(), &sb_rc);
    int sb_h = sb_rc.bottom - sb_rc.top;
    statusbar_.SetParts({width - ScaleDpi(340, hwnd_), width - ScaleDpi(165, hwnd_), -1});

    int bottom_h = show_graph_ ? ScaleDpi(136, hwnd_) : 0;
    int work_top = tb_h + pad;
    int work_h = std::max(80, height - work_top - sb_h - bottom_h - (show_graph_ ? pad * 2 : pad));

    int split_w = ScaleDpi(5, hwnd_);
    int list_x = pad;
    if (show_tree_) {
        int max_tree = std::max(ScaleDpi(140, hwnd_), width - ScaleDpi(280, hwnd_));
        tree_width_ = std::clamp(tree_width_, ScaleDpi(130, hwnd_), max_tree);
        tree_.ShowWindow(SW_SHOW);
        tree_.MoveWindow(pad, work_top, tree_width_, work_h);
        list_x = pad + tree_width_ + split_w;
    } else {
        tree_.ShowWindow(SW_HIDE);
    }

    int list_w = std::max(100, width - list_x - pad);
    list_.MoveWindow(list_x, work_top, list_w, work_h);

    if (show_graph_) {
        int graph_top = work_top + work_h + pad;
        int stats_w = ScaleDpi(210, hwnd_);
        int graph_w = std::max(120, width - stats_w - pad * 3);
        speed_graph_.ShowWindow(SW_SHOW);
        speed_graph_.MoveWindow(pad, graph_top, graph_w, bottom_h);

        int sx = pad * 2 + graph_w;
        ::ShowWindow(stats_box_, SW_SHOW);
        ::MoveWindow(stats_box_, sx, graph_top, stats_w, bottom_h, TRUE);

        int lx = sx + ScaleDpi(12, hwnd_);
        int lw = stats_w - ScaleDpi(24, hwnd_);
        int lh = ScaleDpi(18, hwnd_);
        int ly = graph_top + ScaleDpi(20, hwnd_);
        for (HWND h : {lbl_stats_title_, lbl_active_, lbl_waiting_, lbl_completed_, lbl_total_}) {
            ::ShowWindow(h, SW_SHOW);
            ::MoveWindow(h, lx, ly, lw, lh, TRUE);
            ly += ScaleDpi(21, hwnd_);
        }
    } else {
        speed_graph_.ShowWindow(SW_HIDE);
        for (HWND h : {stats_box_, lbl_stats_title_, lbl_active_, lbl_waiting_, lbl_completed_, lbl_total_}) {
            ::ShowWindow(h, SW_HIDE);
        }
    }
}

void CMainFrame::OnSize(int width, int height) {
    LayoutControls(width, height);
}

void CMainFrame::EnqueueEvent(UiEvent evt) {
    {
        std::lock_guard<std::mutex> lock(event_mtx_);
        event_queue_.push(std::move(evt));
    }
    PostMessage(WM_APP_DRAIN_EVENTS, 0, 0);
}

void CMainFrame::DrainEvents() {
    std::queue<UiEvent> local;
    {
        std::lock_guard<std::mutex> lock(event_mtx_);
        std::swap(local, event_queue_);
    }

    bool need_rebuild = false;
    bool need_badges = false;
    bool need_stats = false;
    bool notif_enabled = engine_.get_settings().get("notifications").as_bool(true);

    while (!local.empty()) {
        UiEvent ev = std::move(local.front());
        local.pop();

        switch (ev.type) {
            case UiEvent::Type::New:
                need_rebuild = true;
                need_badges = true;
                need_stats = true;
                if (engine_.get_settings().get("showProgressWindow").as_bool(false)) {
                    ShowProgressWindowFor(ev.dl.id);
                }
                if (notif_enabled && !ev.dl.filename.empty()) {
                    tray_.show_balloon(L"Syntax Downloader", utf8_to_wide("Downloading: " + ev.dl.filename));
                }
                break;
            case UiEvent::Type::Progress:
                UpdateRowInPlace(ev.dl);
                if (auto pit = progress_dlgs_.find(ev.dl.id); pit != progress_dlgs_.end() && pit->second) {
                    if (auto full = engine_.get_download(ev.dl.id)) pit->second->UpdateSnapshot(*full);
                    else pit->second->UpdateSnapshot(ev.dl);
                }
                break;
            case UiEvent::Type::Complete:
                UpdateRowInPlace(ev.dl);
                if (auto pit = progress_dlgs_.find(ev.dl.id); pit != progress_dlgs_.end() && pit->second) {
                    pit->second->UpdateSnapshot(ev.dl);
                }
                need_badges = true;
                need_stats = true;
                if (notif_enabled) {
                    tray_.show_balloon(L"Download Complete", utf8_to_wide(ev.dl.filename));
                }
                break;
            case UiEvent::Type::Error:
                UpdateRowInPlace(ev.dl);
                if (auto pit = progress_dlgs_.find(ev.dl.id); pit != progress_dlgs_.end() && pit->second) {
                    pit->second->UpdateSnapshot(ev.dl);
                }
                need_badges = true;
                need_stats = true;
                if (notif_enabled) {
                    std::string msg = ev.dl.filename + ": " + ev.dl.error.value_or("Download failed");
                    tray_.show_balloon(L"Download Error", utf8_to_wide(msg), NIIF_ERROR);
                }
                break;
            case UiEvent::Type::Paused:
            case UiEvent::Type::Cancelled:
                UpdateRowInPlace(ev.dl);
                if (auto pit = progress_dlgs_.find(ev.dl.id); pit != progress_dlgs_.end() && pit->second) {
                    pit->second->UpdateSnapshot(ev.dl);
                }
                need_badges = true;
                need_stats = true;
                break;
            case UiEvent::Type::Resumed:
                need_rebuild = true;
                need_badges = true;
                need_stats = true;
                break;
            case UiEvent::Type::Speed: {
                std::wstring spd = L"Speed: " + utf8_to_wide(format_speed(ev.speed));
                ::SetWindowTextW(lbl_stats_title_, spd.c_str());
                break;
            }
            case UiEvent::Type::Focus:
                RestoreAndFocus();
                break;
            case UiEvent::Type::UpdateCheck:
                if (ev.update_res.ok && ev.update_res.update_available) {
                    pending_update_ = std::move(ev.update_res);
                    ShowPendingUpdateIfReady();
                } else if (ev.update_show_no_update_msg && !modal_open_) {
                    modal_open_ = true;
                    if (!ev.update_res.ok) {
                        MessageBoxW(hwnd_, utf8_to_wide(ev.update_res.error).c_str(), L"Update Check", MB_ICONWARNING | MB_OK);
                    } else {
                        MessageBoxW(hwnd_, L"Syntax Downloader is up to date.", L"Update Check", MB_ICONINFORMATION | MB_OK);
                    }
                    modal_open_ = false;
                }
                break;
        }
    }

    if (need_rebuild) RebuildList();
    if (need_badges) UpdateTreeBadges();
    if (need_stats) UpdateStatsAndStatusBar();
}

int CMainFrame::CategoryImageIndex(const std::string& category) const {
    if (category == "Videos") return 5;
    if (category == "Music") return 6;
    if (category == "Documents") return 7;
    if (category == "Programs") return 8;
    if (category == "Compressed") return 9;
    if (category == "Images") return 10;
    return 11;
}

bool CMainFrame::MatchesView(const engine::Download& dl) const {
    auto is_unfinished = [&]() {
        return dl.status == "downloading" || dl.status == "queued" ||
               dl.status == "paused" || dl.status == "error" || dl.status == "cancelled";
    };
    switch (current_view_) {
        case ViewFilter::All: return true;
        case ViewFilter::Unfinished: return is_unfinished();
        case ViewFilter::MainQueue: {
            std::string dq = dl.queue_name.empty() ? "Main Queue" : dl.queue_name;
            std::string want = selected_queue_name_.empty() ? "Main Queue" : selected_queue_name_;
            return iequals_ascii(dq, want);
        }
        case ViewFilter::Completed: return dl.status == "complete";
        case ViewFilter::Scheduled: return dl.status == "scheduled";
        case ViewFilter::CatVideos: return dl.category == "Videos";
        case ViewFilter::CatMusic: return dl.category == "Music";
        case ViewFilter::CatDocuments: return dl.category == "Documents";
        case ViewFilter::CatPrograms: return dl.category == "Programs";
        case ViewFilter::CatCompressed: return dl.category == "Compressed";
        case ViewFilter::CatImages: return dl.category == "Images";
        case ViewFilter::CatOther: return dl.category == "Other";
    }
    return true;
}

bool CMainFrame::MatchesSearch(const engine::Download& dl) const {
    if (search_query_.empty()) return true;
    return to_lower_ascii(dl.filename).find(search_query_) != std::string::npos ||
           to_lower_ascii(dl.url).find(search_query_) != std::string::npos ||
           to_lower_ascii(dl.description).find(search_query_) != std::string::npos;
}

void CMainFrame::RefreshAllViews() {
    RebuildList();
    UpdateTreeBadges();
    UpdateStatsAndStatusBar();
}

void CMainFrame::RebuildList() {
    if (!list_.is_valid()) return;
    std::vector<std::string> sel_ids;
    for (int row : list_.GetSelectedIndices()) {
        if (row >= 0 && row < static_cast<int>(visible_items_.size())) {
            sel_ids.push_back(visible_items_[static_cast<size_t>(row)].id);
        }
    }

    auto all = engine_.get_downloads();
    visible_items_.clear();
    for (auto& d : all) {
        if (MatchesView(d) && MatchesSearch(d)) {
            visible_items_.push_back(std::move(d));
        }
    }

    std::sort(visible_items_.begin(), visible_items_.end(), [&](const engine::Download& a, const engine::Download& b) {
        int cmp = 0;
        switch (sort_col_) {
            case SortColumn::Filename: cmp = _stricmp(a.filename.c_str(), b.filename.c_str()); break;
            case SortColumn::Status: cmp = a.status.compare(b.status); break;
            case SortColumn::Size: cmp = (a.total_size < b.total_size) ? -1 : (a.total_size > b.total_size ? 1 : 0); break;
            case SortColumn::Speed: cmp = (a.speed < b.speed) ? -1 : (a.speed > b.speed ? 1 : 0); break;
            case SortColumn::Progress: cmp = (a.progress < b.progress) ? -1 : (a.progress > b.progress ? 1 : 0); break;
            case SortColumn::Description: cmp = a.url.compare(b.url); break;
            case SortColumn::DateAdded:
            default:
                cmp = a.date_added.compare(b.date_added);
                break;
        }
        return sort_dir_ > 0 ? (cmp < 0) : (cmp > 0);
    });

    ::SendMessageW(list_.hwnd(), WM_SETREDRAW, FALSE, 0);
    list_.DeleteAllItems();
    row_index_by_id_.clear();

    for (int i = 0; i < static_cast<int>(visible_items_.size()); ++i) {
        const auto& dl = visible_items_[static_cast<size_t>(i)];
        row_index_by_id_[dl.id] = i;
        list_.InsertItem(i, utf8_to_wide(dl.filename), CategoryImageIndex(dl.category), i);
        list_.SetItemText(i, 1, FormatStatusText(dl));
        list_.SetItemText(i, 2, FormatSizeText(dl));
        list_.SetItemText(i, 3, dl.status == "downloading" ? utf8_to_wide(format_speed(dl.speed)) : L"");
        list_.SetItemText(i, 4, FormatEtaText(dl));
        list_.SetItemText(i, 5, utf8_to_wide(dl.description.empty() ? dl.url : dl.description));
        list_.SetItemText(i, 6, utf8_to_wide(format_local_datetime(dl.date_added)));

        if (std::find(sel_ids.begin(), sel_ids.end(), dl.id) != sel_ids.end()) {
            list_.SelectRow(i);
        }
    }
    list_.SetSortArrow(static_cast<int>(sort_col_), sort_dir_);
    ::SendMessageW(list_.hwnd(), WM_SETREDRAW, TRUE, 0);
    list_.Invalidate();
}

void CMainFrame::UpdateRowInPlace(const engine::Download& dl) {
    auto it = row_index_by_id_.find(dl.id);
    if (it == row_index_by_id_.end()) {
        if (MatchesView(dl) && MatchesSearch(dl)) RebuildList();
        return;
    }
    int row = it->second;
    if (row < 0 || row >= static_cast<int>(visible_items_.size())) return;

    auto full = engine_.get_download(dl.id);
    const engine::Download& latest = full ? *full : dl;
    if (!MatchesView(latest) || !MatchesSearch(latest)) {
        RebuildList();
        return;
    }

    visible_items_[static_cast<size_t>(row)] = latest;
    list_.SetItemText(row, 0, utf8_to_wide(latest.filename));
    list_.SetItemImage(row, CategoryImageIndex(latest.category));
    list_.SetItemText(row, 1, FormatStatusText(latest));
    list_.SetItemText(row, 2, FormatSizeText(latest));
    list_.SetItemText(row, 3, latest.status == "downloading" ? utf8_to_wide(format_speed(latest.speed)) : L"");
    list_.SetItemText(row, 4, FormatEtaText(latest));
}

void CMainFrame::UpdateTreeBadges() {
    auto all = engine_.get_downloads();
    size_t c_all = all.size();
    size_t c_unf = 0, c_fin = 0, c_sch = 0;
    size_t c_vid = 0, c_mus = 0, c_doc = 0, c_prg = 0, c_cmp = 0, c_img = 0, c_oth = 0;

    for (const auto& d : all) {
        if (d.status == "complete") ++c_fin;
        else if (d.status == "scheduled") ++c_sch;
        else ++c_unf;

        if (d.category == "Videos") ++c_vid;
        else if (d.category == "Music") ++c_mus;
        else if (d.category == "Documents") ++c_doc;
        else if (d.category == "Programs") ++c_prg;
        else if (d.category == "Compressed") ++c_cmp;
        else if (d.category == "Images") ++c_img;
        else ++c_oth;
    }

    auto fmt = [](const wchar_t* name, size_t n) -> std::wstring {
        if (n == 0) return name;
        return std::wstring(name) + L" (" + std::to_wstring(n) + L")";
    };
    tree_.SetItemText(ti_all_, fmt(L"All Downloads", c_all));
    tree_.SetItemText(ti_unfinished_, fmt(L"Unfinished", c_unf));
    tree_.SetItemText(ti_finished_, fmt(L"Finished", c_fin));
    tree_.SetItemText(ti_scheduled_, fmt(L"Scheduled", c_sch));
    for (size_t qi = 0; qi < ti_queue_items_.size() && qi < tree_queue_names_.size(); ++qi) {
        size_t qcnt = 0;
        const std::string& qn = tree_queue_names_[qi];
        for (const auto& d : all) {
            std::string dq = d.queue_name.empty() ? "Main Queue" : d.queue_name;
            if (iequals_ascii(dq, qn)) ++qcnt;
        }
        tree_.SetItemText(ti_queue_items_[qi], fmt(utf8_to_wide(qn).c_str(), qcnt));
    }
    tree_.SetItemText(ti_videos_, fmt(L"Video", c_vid));
    tree_.SetItemText(ti_music_, fmt(L"Music", c_mus));
    tree_.SetItemText(ti_docs_, fmt(L"Documents", c_doc));
    tree_.SetItemText(ti_programs_, fmt(L"Programs", c_prg));
    tree_.SetItemText(ti_compressed_, fmt(L"Compressed", c_cmp));
    tree_.SetItemText(ti_images_, fmt(L"Images", c_img));
    tree_.SetItemText(ti_other_, fmt(L"Other", c_oth));
}

void CMainFrame::UpdateStatsAndStatusBar() {
    auto st = engine_.get_stats();
    ::SetWindowTextW(lbl_active_, (L"Active downloads: " + std::to_wstring(st.active_downloads)).c_str());
    ::SetWindowTextW(lbl_waiting_, (L"Waiting: " + std::to_wstring(st.queued_downloads)).c_str());
    ::SetWindowTextW(lbl_completed_, (L"Completed: " + std::to_wstring(st.completed_downloads)).c_str());
    ::SetWindowTextW(lbl_total_, (L"Total: " + std::to_wstring(st.total_downloads)).c_str());

    uint64_t lim = engine_.current_speed_limit();
    std::wstring status_txt = L"Ready";
    if (st.active_downloads > 0) {
        status_txt = L"Downloading (" + std::to_wstring(st.active_downloads) + L" active)";
    }
    if (lim > 0) {
        status_txt += L"  |  Limit: " + utf8_to_wide(format_speed(lim));
    }
    statusbar_.SetPaneText(0, status_txt);
    statusbar_.SetPaneText(1, L"Downloaded today: " + utf8_to_wide(format_bytes(st.today_downloaded)));
    statusbar_.SetPaneText(2, L"Syntax Downloader v" + utf8_to_wide(engine::kAppVersion));

    std::wstring title = L"Syntax Downloader - " + std::to_wstring(st.total_downloads) +
                         (st.total_downloads == 1 ? L" download" : L" downloads");
    SetWindowTextW(title);
}

void CMainFrame::ShowAddDialog(const std::string& prefill_url, bool schedule) {
    if (modal_open_) return;
    modal_open_ = true;
    CAddDownloadDialog dlg(engine_.get_settings(), prefill_url, schedule);
    if (dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Add new download", 506, 408) == IDOK) {
        const auto& in = dlg.result_input();
        if (!in.playlist_urls.empty()) {
            for (const auto& u : in.playlist_urls) {
                JsonValue opts = JsonValue::object();
                opts.set("maxSegments", in.max_segments);
                opts.set("startImmediate", !in.scheduled);
                opts.set("queueName", in.queue_name);
                opts.set("authHeader", in.auth_header);
                opts.set("mediaFormat", in.media_format);
                opts.set("embedThumbnail", in.embed_thumbnail);
                opts.set("writeSubtitles", in.write_subtitles);
                opts.set("isStream", true);
                if (in.scheduled) opts.set("scheduleTime", in.schedule_iso_utc);
                std::optional<std::string> dir;
                if (!in.save_dir.empty()) dir = in.save_dir;
                std::string perr;
                engine_.add_download(u, std::nullopt, dir, opts, perr);
            }
            RefreshAllViews();
            modal_open_ = false;
            return;
        }

        JsonValue opts = JsonValue::object();
        opts.set("maxSegments", in.max_segments);
        opts.set("startImmediate", !in.scheduled);
        opts.set("sha256", in.sha256);
        opts.set("description", in.description);
        opts.set("queueName", in.queue_name);
        opts.set("authHeader", in.auth_header);
        opts.set("mediaFormat", in.media_format);
        opts.set("embedThumbnail", in.embed_thumbnail);
        opts.set("writeSubtitles", in.write_subtitles);
        if (in.scheduled) opts.set("scheduleTime", in.schedule_iso_utc);

        std::string dup_action = engine_.get_settings().get("duplicateAction").as_string("ask");
        if (dup_action == "ask") {
            std::string check_fn = in.filename.empty() ? sanitize_filename(engine::url_filename_from_url(in.url)) : in.filename;
            if (auto dup = engine_.find_duplicate_download(in.url, check_fn, in.save_dir)) {
                bool can_res = (dup->status == "paused" || dup->status == "error" || dup->status == "cancelled");
                CDuplicateDialog ddlg(utf8_to_wide(dup->filename), can_res);
                if (ddlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Duplicate Download", 446, 146) != IDOK ||
                    ddlg.choice() == CDuplicateDialog::Choice::Cancel) {
                    modal_open_ = false;
                    return;
                }
                if (ddlg.choice() == CDuplicateDialog::Choice::Resume) {
                    engine_.resume_download(dup->id);
                    RefreshAllViews();
                    modal_open_ = false;
                    return;
                }
                if (ddlg.choice() == CDuplicateDialog::Choice::Overwrite) {
                    opts.set("onDuplicate", "overwrite");
                }
            }
        }

        std::optional<std::string> fn;
        if (!in.filename.empty()) fn = in.filename;
        std::optional<std::string> dir;
        if (!in.save_dir.empty()) dir = in.save_dir;

        std::string err;
        if (!engine_.add_download(in.url, fn, dir, opts, err)) {
            MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Error Starting Download", MB_ICONERROR | MB_OK);
        } else {
            RefreshAllViews();
        }
    }
    modal_open_ = false;
}

void CMainFrame::ShowBatchDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    CBatchDownloadDialog dlg(engine_.get_settings());
    if (dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Add batch download", 542, 412) == IDOK) {
        const auto& res = dlg.result_input();
        size_t added = 0;
        std::string last_err;
        for (const auto& u : res.urls) {
            JsonValue opts = JsonValue::object();
            opts.set("maxSegments", res.max_segments);
            opts.set("startImmediate", res.start_immediate);
            std::optional<std::string> dir;
            if (!res.save_dir.empty()) dir = res.save_dir;
            std::string err;
            if (engine_.add_download(u, std::nullopt, dir, opts, err)) {
                ++added;
            } else {
                last_err = err;
            }
        }
        RefreshAllViews();
        if (added == 0 && !last_err.empty()) {
            MessageBoxW(hwnd_, utf8_to_wide(last_err).c_str(), L"Batch Download", MB_ICONERROR | MB_OK);
        }
    }
    modal_open_ = false;
}

void CMainFrame::ShowSiteGrabberDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    CSiteGrabberDialog dlg(engine_.get_settings());
    if (dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Site grabber", 624, 464) == IDOK) {
        const auto& res = dlg.result_input();
        for (const auto& u : res.urls) {
            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", res.start_immediate);
            std::optional<std::string> dir;
            if (!res.save_dir.empty()) dir = res.save_dir;
            std::string err;
            engine_.add_download(u, std::nullopt, dir, opts, err);
        }
        RefreshAllViews();
    }
    modal_open_ = false;
}

void CMainFrame::ShowBandwidthScheduleDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    CBandwidthScheduleDialog dlg(engine_);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Bandwidth schedule", 456, 290);
    if (dlg.saved()) {
        UpdateStatsAndStatusBar();
    }
    modal_open_ = false;
}

void CMainFrame::RebuildQueueTreeNodes() {
    if (!tree_.is_valid() || !ti_queues_) return;
    for (HTREEITEM h : ti_queue_items_) {
        TreeView_DeleteItem(tree_.hwnd(), h);
    }
    ti_queue_items_.clear();
    tree_queue_names_.clear();
    ti_main_queue_ = nullptr;

    auto queues = engine_.get_queues();
    for (size_t i = 0; i < queues.size(); ++i) {
        HTREEITEM item = tree_.InsertItem(
            utf8_to_wide(queues[i].name), 4, 4, ti_queues_, static_cast<LPARAM>(100 + static_cast<int>(i)));
        if (i == 0) ti_main_queue_ = item;
        ti_queue_items_.push_back(item);
        tree_queue_names_.push_back(queues[i].name);
    }
    tree_.Expand(ti_queues_);
}

void CMainFrame::ShowQueuesDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    CQueuesDialog dlg(engine_);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Manage Download Queues", 554, 404);
    modal_open_ = false;
    if (dlg.modified()) {
        RebuildQueueTreeNodes();
        RefreshAllViews();
    }
}

void CMainFrame::ShowRefreshUrlDialog() {
    auto sel = SelectedDownloads();
    if (sel.empty() || modal_open_) return;
    modal_open_ = true;
    CRefreshUrlDialog dlg(utf8_to_wide(sel[0].filename), sel[0].url);
    if (dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Refresh Download Address", 516, 186) == IDOK) {
        std::string err;
        if (!engine_.refresh_download_url(sel[0].id, dlg.new_url(), &err, true)) {
            MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Refresh URL", MB_ICONERROR | MB_OK);
        } else {
            RefreshAllViews();
        }
    }
    modal_open_ = false;
}

void CMainFrame::ShowProgressWindowFor(const std::string& id) {
    auto it = progress_dlgs_.find(id);
    if (it != progress_dlgs_.end() && it->second && it->second->is_valid()) {
        if (auto cur = engine_.get_download(id)) it->second->UpdateSnapshot(*cur);
        it->second->ShowWindow(SW_SHOW);
        return;
    }
    auto dlg = std::make_unique<CDownloadProgressDlg>(engine_, id, theme_);
    if (dlg->CreateModeless(hwnd_, GetModuleHandleW(nullptr))) {
        progress_dlgs_[id] = std::move(dlg);
    }
}

void CMainFrame::ToggleDropBasket(bool show, bool persist) {
    show_drop_basket_ = show;
    drop_basket_.SetVisible(show);
    if (menubar_) {
        CheckMenuItem(menubar_, IDM_VIEW_DROP_BASKET, MF_BYCOMMAND | (show_drop_basket_ ? MF_CHECKED : MF_UNCHECKED));
    }
    if (persist) {
        JsonValue upd = JsonValue::object();
        upd.set("showDropBasket", show_drop_basket_);
        engine_.update_settings(upd);
    }
}

void CMainFrame::ShowVerifyHashDialog(const std::wstring& initial_path) {
    if (modal_open_) return;
    modal_open_ = true;
    std::wstring path = initial_path;
    if (path.empty()) {
        auto sel = SelectedDownloads();
        if (!sel.empty() && sel[0].status == "complete") {
            path = win32::join_path(utf8_to_wide(sel[0].save_dir), utf8_to_wide(sel[0].filename));
        }
    }
    CVerifyHashDialog dlg(path);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Verify SHA-256 Checksum", 506, 224);
    modal_open_ = false;
}

void CMainFrame::ClearCompletedDownloads() {
    size_t n = engine_.clear_completed();
    RefreshAllViews();
    statusbar_.SetPaneText(0, n > 0
        ? (L"Cleared " + std::to_wstring(n) + L" finished item(s)")
        : L"No completed or stopped items to clear");
}

void CMainFrame::SetQuickSpeedLimit(uint64_t bytes_per_sec) {
    JsonValue upd = JsonValue::object();
    upd.set("speedLimit", bytes_per_sec);
    engine_.update_settings(upd);
    engine_.set_speed_limit(bytes_per_sec);
    UpdateStatsAndStatusBar();
}

void CMainFrame::UpdateSpeedMenuChecks() {
    if (!speed_menu_) return;
    uint64_t cur = engine_.current_speed_limit();
    struct Preset { WORD id; uint64_t bps; };
    const Preset presets[] = {
        {IDM_SPEED_UNLIMITED, 0ULL},
        {IDM_SPEED_512K, 512ULL * 1024ULL},
        {IDM_SPEED_1M, 1024ULL * 1024ULL},
        {IDM_SPEED_2M, 2048ULL * 1024ULL},
        {IDM_SPEED_5M, 5120ULL * 1024ULL},
        {IDM_SPEED_10M, 10240ULL * 1024ULL},
    };
    bool matched_preset = false;
    for (const auto& p : presets) {
        bool hit = (cur == p.bps);
        if (hit) matched_preset = true;
        CheckMenuItem(speed_menu_, p.id, MF_BYCOMMAND | (hit ? MF_CHECKED : MF_UNCHECKED));
    }
    CheckMenuItem(speed_menu_, IDM_SPEED_CUSTOM, MF_BYCOMMAND | (!matched_preset ? MF_CHECKED : MF_UNCHECKED));
}

void CMainFrame::ApplyTheme(const std::string& theme_id, bool persist) {
    theme_ = get_theme(theme_id);
    if (persist) {
        JsonValue upd = JsonValue::object();
        upd.set("theme", theme_.id);
        engine_.update_settings(upd);
    }

    if (frame_brush_) DeleteObject(frame_brush_);
    if (panel_brush_) DeleteObject(panel_brush_);
    if (list_brush_) DeleteObject(list_brush_);
    frame_brush_ = CreateSolidBrush(theme_.frame_bg);
    panel_brush_ = CreateSolidBrush(theme_.panel_bg);
    list_brush_ = CreateSolidBrush(theme_.list_bg);

    apply_window_dark_titlebar(hwnd_, theme_.is_dark);

    if (tree_.is_valid()) {
        TreeView_SetBkColor(tree_.hwnd(), theme_.list_bg);
        TreeView_SetTextColor(tree_.hwnd(), theme_.text);
    }
    if (list_.is_valid()) {
        ListView_SetBkColor(list_.hwnd(), theme_.list_bg);
        ListView_SetTextBkColor(list_.hwnd(), theme_.list_bg);
        ListView_SetTextColor(list_.hwnd(), theme_.text);
    }
    if (stats_box_) {
        if (HMODULE ux = LoadLibraryW(L"uxtheme.dll")) {
            using SetThemeFn = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
            if (auto fn = reinterpret_cast<SetThemeFn>(GetProcAddress(ux, "SetWindowTheme"))) {
                fn(stats_box_, theme_.is_dark ? L"" : nullptr, theme_.is_dark ? L"" : nullptr);
            }
            FreeLibrary(ux);
        }
    }
    if (speed_graph_.is_valid()) {
        speed_graph_.SetTheme(theme_);
    }
    drop_basket_.SetTheme(theme_);
    for (auto& [pid, pdlg] : progress_dlgs_) {
        if (pdlg) pdlg->SetTheme(theme_);
    }
    UpdateThemeMenuChecks();
    if (hwnd_) {
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
    }
}

void CMainFrame::UpdateThemeMenuChecks() {
    if (!theme_menu_) return;
    CheckMenuItem(theme_menu_, IDM_THEME_LIGHT, MF_BYCOMMAND | (theme_.id == "light" ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(theme_menu_, IDM_THEME_DARK, MF_BYCOMMAND | (theme_.id == "dark" ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(theme_menu_, IDM_THEME_OCEAN, MF_BYCOMMAND | (theme_.id == "ocean" ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(theme_menu_, IDM_THEME_EMERALD, MF_BYCOMMAND | (theme_.id == "emerald" ? MF_CHECKED : MF_UNCHECKED));
}

void CMainFrame::HandleDroppedUrls(const std::vector<std::string>& urls) {
    if (urls.empty()) return;
    RestoreAndFocus();
    if (urls.size() == 1) {
        ShowAddDialog(urls[0], false);
    } else {
        for (const auto& u : urls) {
            JsonValue opts = JsonValue::object();
            opts.set("startImmediate", true);
            std::string err;
            engine_.add_download(u, std::nullopt, std::nullopt, opts, err);
        }
        RefreshAllViews();
    }
}

void CMainFrame::HandleDroppedFiles(HDROP hdrop) {
    UINT count = DragQueryFileW(hdrop, 0xFFFFFFFF, nullptr, 0);
    std::vector<std::string> collected;
    for (UINT i = 0; i < count; ++i) {
        wchar_t path[MAX_PATH]{};
        if (DragQueryFileW(hdrop, i, path, MAX_PATH) == 0) continue;
        std::wstring ext;
        if (const wchar_t* dot = wcsrchr(path, L'.')) {
            for (const wchar_t* p = dot; *p; ++p) ext += static_cast<wchar_t>(towlower(*p));
        }
        if (ext == L".url" || ext == L".txt" || ext == L".lst") {
            std::string content;
            if (!win32::read_all_bytes(path, content)) continue;
            if (ext == L".url") {
                size_t pos = content.find("URL=");
                if (pos == std::string::npos) pos = content.find("url=");
                if (pos != std::string::npos) {
                    size_t end = content.find_first_of("\r\n", pos + 4);
                    std::string u = trim_ascii(content.substr(pos + 4, end == std::string::npos ? std::string::npos : end - (pos + 4)));
                    if (u.rfind("http://", 0) == 0 || u.rfind("https://", 0) == 0) {
                        collected.push_back(std::move(u));
                    }
                }
            } else {
                auto parsed = engine::parse_batch_urls(content, 200);
                collected.insert(collected.end(), parsed.begin(), parsed.end());
            }
        }
    }
    if (!collected.empty()) {
        auto* urls = new std::vector<std::string>(std::move(collected));
        if (!::PostMessageW(hwnd_, WM_APP_DROPPED_URLS, 0, reinterpret_cast<LPARAM>(urls))) {
            delete urls;
        }
    }
}

void CMainFrame::SaveWindowPreferences() {
    if (!hwnd_) return;
    int scale_100 = ScaleDpi(100, hwnd_);
    auto unscale = [scale_100](int px) { return scale_100 > 0 ? MulDiv(px, 100, scale_100) : px; };

    WINDOWPLACEMENT wp{};
    wp.length = sizeof(wp);
    JsonValue upd = JsonValue::object();
    if (GetWindowPlacement(hwnd_, &wp)) {
        int raw_w = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        int raw_h = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
        if (raw_w >= 400 && raw_h >= 300) {
            upd.set("windowWidth", std::clamp(unscale(raw_w), 800, 3840));
            upd.set("windowHeight", std::clamp(unscale(raw_h), 500, 2160));
        }
    }
    upd.set("treeWidth", std::clamp(unscale(tree_width_), 140, 480));
    upd.set("showTree", show_tree_);
    upd.set("showGraph", show_graph_);
    upd.set("showDropBasket", show_drop_basket_);
    engine_.update_settings(upd);
}

void CMainFrame::ShowOptionsDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    COptionsDialog dlg(engine_);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Options", 528, 434);
    modal_open_ = false;
    if (dlg.install_launched()) {
        force_quit_ = true;
        DestroyWindow(hwnd_);
        return;
    }
    if (dlg.settings_saved()) {
        auto cfg = engine_.get_settings();
        std::string new_theme = cfg.get("theme").as_string("light");
        if (new_theme != theme_.id) {
            ApplyTheme(new_theme, false);
        }
        if (cfg.get("autoCheckUpdates").as_bool(true)) {
            SetTimer(kPeriodicUpdateTimerId, kPeriodicUpdateIntervalMs);
        } else {
            KillTimer(kPeriodicUpdateTimerId);
        }
        RefreshAllViews();
    }
    ShowPendingUpdateIfReady();
}

void CMainFrame::ShowExtensionDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    CExtensionDialog dlg(engine_);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Browser extension", 450, 290);
    modal_open_ = false;
}

void CMainFrame::ShowAboutDialog() {
    if (modal_open_) return;
    modal_open_ = true;
    CAboutDialog dlg;
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"About Syntax Downloader", 430, 290);
    modal_open_ = false;
}

void CMainFrame::RestoreAndFocus() {
    ::ShowWindow(hwnd_, IsIconic(hwnd_) ? SW_RESTORE : SW_SHOW);
    ::SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    ::SetWindowPos(hwnd_, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ::BringWindowToTop(hwnd_);
    ::SetForegroundWindow(hwnd_);
}

void CMainFrame::CheckForUpdatesAsync(bool show_no_update_msg) {
    std::thread([this, show_no_update_msg]() {
        auto res = engine_.check_for_updates();
        if ((res.ok && res.update_available) || show_no_update_msg) {
            UiEvent ev;
            ev.type = UiEvent::Type::UpdateCheck;
            ev.update_res = std::move(res);
            ev.update_show_no_update_msg = show_no_update_msg;
            EnqueueEvent(std::move(ev));
        }
    }).detach();
}

void CMainFrame::ShowPendingUpdateIfReady() {
    if (!pending_update_ || modal_open_) return;
    auto res = std::move(*pending_update_);
    pending_update_.reset();
    if (!res.ok || !res.update_available) return;

    if (!::IsWindowVisible(hwnd_) || ::IsIconic(hwnd_)) {
        tray_.show_balloon(
            L"Update Available",
            L"Syntax Downloader v" + utf8_to_wide(res.remote_version) + L" is ready to install.");
        RestoreAndFocus();
    }

    modal_open_ = true;
    CUpdateDialog dlg(res, &engine_);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Update Available", 450, 340);
    modal_open_ = false;
    if (dlg.install_launched()) {
        force_quit_ = true;
        DestroyWindow(hwnd_);
    }
}

std::vector<engine::Download> CMainFrame::SelectedDownloads() const {
    std::vector<engine::Download> out;
    for (int row : list_.GetSelectedIndices()) {
        if (row >= 0 && row < static_cast<int>(visible_items_.size())) {
            out.push_back(visible_items_[static_cast<size_t>(row)]);
        }
    }
    return out;
}

void CMainFrame::OpenSelectedFile() {
    auto sel = SelectedDownloads();
    if (sel.empty()) return;
    for (const auto& d : sel) {
        if (d.status == "complete") {
            std::wstring full = win32::join_path(utf8_to_wide(d.save_dir), utf8_to_wide(d.filename));
            std::string err;
            if (!win32::open_with_shell(full, &err)) {
                MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Open File", MB_ICONERROR | MB_OK);
            }
            return;
        }
    }
    if (sel[0].status == "paused" || sel[0].status == "error" || sel[0].status == "cancelled") {
        engine_.resume_download(sel[0].id);
        RefreshAllViews();
    } else {
        OpenSelectedFolder();
    }
}

void CMainFrame::OpenSelectedFolder() {
    auto sel = SelectedDownloads();
    std::wstring target;
    if (!sel.empty() && !sel[0].save_dir.empty()) {
        target = utf8_to_wide(sel[0].save_dir);
    } else {
        target = utf8_to_wide(engine_.get_settings().get("downloadDir").as_string());
    }
    if (!target.empty()) {
        win32::create_directories(target);
        win32::open_with_shell(target);
    }
}

void CMainFrame::ResumeSelected() {
    for (const auto& d : SelectedDownloads()) {
        engine_.resume_download(d.id);
    }
    RefreshAllViews();
}

void CMainFrame::StopSelected() {
    for (const auto& d : SelectedDownloads()) {
        if (d.status != "complete" && d.status != "cancelled") {
            engine_.cancel_download(d.id);
        }
    }
    RefreshAllViews();
}

void CMainFrame::DeleteSelected() {
    auto sel = SelectedDownloads();
    if (sel.empty() || modal_open_) return;
    std::wstring prompt = sel.size() == 1
        ? (L"Remove \"" + utf8_to_wide(sel[0].filename) + L"\" from the download list?")
        : (L"Remove " + std::to_wstring(sel.size()) + L" downloads from the list?");
    bool any_complete = std::any_of(sel.begin(), sel.end(), [](const engine::Download& d) { return d.status == "complete"; });
    modal_open_ = true;
    CConfirmDeleteDialog dlg(prompt, any_complete);
    INT_PTR res = dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Confirm Delete", 418, 166);
    modal_open_ = false;
    if (res != IDOK) return;

    for (const auto& d : sel) {
        engine_.delete_download(d.id, dlg.delete_files());
    }
    RefreshAllViews();
}

void CMainFrame::CopySelectedUrl() {
    auto sel = SelectedDownloads();
    if (!sel.empty()) {
        win32::set_clipboard_text(hwnd_, sel[0].url);
    }
}

void CMainFrame::ShowSelectedProperties() {
    auto sel = SelectedDownloads();
    if (sel.empty() || modal_open_) return;
    modal_open_ = true;
    CPropertiesDialog dlg(sel[0]);
    dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Download properties", 542, 504);
    modal_open_ = false;
}

void CMainFrame::ShowContextMenu(POINT screen_pt) {
    auto sel = SelectedDownloads();
    if (sel.empty()) return;
    const auto& dl = sel[0];

    bool can_resume = (dl.status == "paused" || dl.status == "error" || dl.status == "queued" || dl.status == "cancelled");
    bool can_stop = (dl.status != "complete" && dl.status != "cancelled");
    bool is_complete = (dl.status == "complete");

    HMENU m_move_q = CreatePopupMenu();
    auto queues = engine_.get_queues();
    for (size_t qi = 0; qi < queues.size() && qi < 32; ++qi) {
        bool cur_q = iequals_ascii(dl.queue_name.empty() ? "Main Queue" : dl.queue_name, queues[qi].name);
        AppendMenuW(m_move_q, MF_STRING | (cur_q ? MF_CHECKED : 0),
                    static_cast<UINT_PTR>(IDM_MOVE_QUEUE_BASE + qi), utf8_to_wide(queues[qi].name).c_str());
    }

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | (is_complete ? 0 : MF_GRAYED), IDM_OPEN_FILE, L"Open file\tEnter");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_FOLDER, L"Open folder");
    AppendMenuW(menu, MF_STRING, IDM_SHOW_PROGRESS, L"Show progress window");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (can_resume ? 0 : MF_GRAYED), IDM_RESUME_SEL, L"Resume");
    AppendMenuW(menu, MF_STRING | (can_stop ? 0 : MF_GRAYED), IDM_STOP_SEL, L"Stop");
    AppendMenuW(menu, MF_STRING | (can_resume ? 0 : MF_GRAYED), IDM_REFRESH_URL, L"Refresh download address...");
    AppendMenuW(menu, MF_STRING, IDM_DELETE_SEL, L"Delete\tDel");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(m_move_q), L"Move to Queue");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_COPY_URL, L"Copy download link");
    AppendMenuW(menu, MF_STRING, IDM_PROPERTIES, L"Download properties...");

    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON, screen_pt.x, screen_pt.y, 0, hwnd_, nullptr);
    DestroyMenu(menu);
}

bool CMainFrame::OnCommand(WORD id, WORD code, HWND src) {
    if (src == search_edit_ && code == EN_CHANGE) {
        wchar_t buf[512]{};
        ::GetWindowTextW(search_edit_, buf, 512);
        search_query_ = to_lower_ascii(trim_ascii(wide_to_utf8(buf)));
        RebuildList();
        return true;
    }

    switch (id) {
        case win32::TrayIcon::kCmdOpen:
            RestoreAndFocus();
            return true;
        case win32::TrayIcon::kCmdStartAll:
        case IDM_START_QUEUE:
            engine_.resume_all();
            RefreshAllViews();
            return true;
        case win32::TrayIcon::kCmdStopAll:
        case IDM_STOP_QUEUE:
            engine_.pause_all();
            RefreshAllViews();
            return true;
        case win32::TrayIcon::kCmdExit:
        case IDM_EXIT:
            force_quit_ = true;
            DestroyWindow(hwnd_);
            return true;

        case IDM_ADD_DOWNLOAD:
            ShowAddDialog();
            return true;
        case IDM_ADD_BATCH:
            ShowBatchDialog();
            return true;
        case IDM_SITE_GRABBER:
            ShowSiteGrabberDialog();
            return true;
        case IDM_SCHEDULE_DOWNLOAD:
            ShowAddDialog("", true);
            return true;
        case IDM_MANAGE_QUEUES:
            ShowQueuesDialog();
            return true;
        case IDM_REFRESH_URL:
            ShowRefreshUrlDialog();
            return true;
        case IDM_SHOW_PROGRESS: {
            auto sel = SelectedDownloads();
            if (!sel.empty()) ShowProgressWindowFor(sel[0].id);
            return true;
        }
        case IDM_EXPORT_URLS: {
            std::wstring path = BrowseForSaveFileDialog(hwnd_, L"Export URL List", L"urls.txt",
                                                        L"URL Lists (*.txt;*.ef2)\0*.txt;*.ef2\0All Files (*.*)\0*.*\0");
            if (!path.empty()) {
                size_t cnt = 0; std::string err;
                if (engine_.export_url_list(path, cnt, err)) {
                    MessageBoxW(hwnd_, (L"Exported " + std::to_wstring(cnt) + L" URL(s).").c_str(),
                                L"Export URLs", MB_ICONINFORMATION | MB_OK);
                } else {
                    MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Export Error", MB_ICONERROR | MB_OK);
                }
            }
            return true;
        }
        case IDM_IMPORT_URLS: {
            std::wstring path = BrowseForOpenFileDialog(hwnd_, L"Import URL List",
                                                        L"URL Lists (*.txt;*.ef2)\0*.txt;*.ef2\0All Files (*.*)\0*.*\0");
            if (!path.empty()) {
                size_t cnt = 0; std::string err;
                if (engine_.import_url_list(path, false, cnt, err)) {
                    RefreshAllViews();
                    MessageBoxW(hwnd_, (L"Imported " + std::to_wstring(cnt) + L" URL(s) as paused.").c_str(),
                                L"Import URLs", MB_ICONINFORMATION | MB_OK);
                } else {
                    MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Import Error", MB_ICONERROR | MB_OK);
                }
            }
            return true;
        }
        case IDM_VERIFY_CHECKSUM:
            ShowVerifyHashDialog();
            return true;
        case IDM_CLEAR_COMPLETED:
            ClearCompletedDownloads();
            return true;
        case IDM_BANDWIDTH_SCHED:
            ShowBandwidthScheduleDialog();
            return true;
        case IDM_SPEED_UNLIMITED:
            SetQuickSpeedLimit(0ULL);
            return true;
        case IDM_SPEED_512K:
            SetQuickSpeedLimit(512ULL * 1024ULL);
            return true;
        case IDM_SPEED_1M:
            SetQuickSpeedLimit(1024ULL * 1024ULL);
            return true;
        case IDM_SPEED_2M:
            SetQuickSpeedLimit(2048ULL * 1024ULL);
            return true;
        case IDM_SPEED_5M:
            SetQuickSpeedLimit(5120ULL * 1024ULL);
            return true;
        case IDM_SPEED_10M:
            SetQuickSpeedLimit(10240ULL * 1024ULL);
            return true;
        case IDM_SPEED_CUSTOM: {
            if (!modal_open_) {
                modal_open_ = true;
                CSpeedLimitDialog dlg(engine_.current_speed_limit());
                if (dlg.DoModal(hwnd_, GetModuleHandleW(nullptr), L"Custom Speed Limit", 342, 142) == IDOK) {
                    SetQuickSpeedLimit(dlg.speed_bytes_per_sec());
                }
                modal_open_ = false;
            }
            return true;
        }
        case IDM_OPEN_DEFAULT_FOLDER: {
            std::wstring folder = utf8_to_wide(engine_.get_settings().get("downloadDir").as_string());
            if (!folder.empty()) {
                win32::create_directories(folder);
                win32::open_with_shell(folder);
            }
            return true;
        }
        case IDM_EXPORT_HISTORY: {
            std::wstring path = BrowseForSaveFileDialog(hwnd_, L"Export Download History", L"syntax-downloads.json",
                                                        L"JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0");
            if (!path.empty()) {
                size_t cnt = 0;
                std::string err;
                if (engine_.export_downloads(path, cnt, err)) {
                    MessageBoxW(hwnd_, (L"Exported " + std::to_wstring(cnt) + L" download(s).").c_str(),
                                L"Export History", MB_ICONINFORMATION | MB_OK);
                } else {
                    MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Export Error", MB_ICONERROR | MB_OK);
                }
            }
            return true;
        }
        case IDM_IMPORT_HISTORY: {
            std::wstring path = BrowseForOpenFileDialog(hwnd_, L"Import Download History");
            if (!path.empty()) {
                size_t cnt = 0;
                std::string err;
                if (engine_.import_downloads(path, cnt, err)) {
                    RefreshAllViews();
                    MessageBoxW(hwnd_, (L"Imported " + std::to_wstring(cnt) + L" download(s).").c_str(),
                                L"Import History", MB_ICONINFORMATION | MB_OK);
                } else {
                    MessageBoxW(hwnd_, utf8_to_wide(err).c_str(), L"Import Error", MB_ICONERROR | MB_OK);
                }
            }
            return true;
        }
        case IDM_EXTENSION:
            ShowExtensionDialog();
            return true;

        case IDM_RESUME_SEL:
            ResumeSelected();
            return true;
        case IDM_STOP_SEL:
            StopSelected();
            return true;
        case IDM_DELETE_SEL:
            DeleteSelected();
            return true;
        case IDM_OPEN_FILE:
            OpenSelectedFile();
            return true;
        case IDM_OPEN_FOLDER:
            OpenSelectedFolder();
            return true;
        case IDM_SELECT_ALL:
            list_.SelectAll();
            return true;
        case IDM_COPY_URL:
            CopySelectedUrl();
            return true;
        case IDM_PROPERTIES:
            ShowSelectedProperties();
            return true;

        case IDM_VIEW_ALL:
            current_view_ = ViewFilter::All;
            tree_.SelectItem(ti_all_);
            RebuildList();
            return true;
        case IDM_VIEW_UNFINISHED:
            current_view_ = ViewFilter::Unfinished;
            tree_.SelectItem(ti_unfinished_);
            RebuildList();
            return true;
        case IDM_VIEW_FINISHED:
            current_view_ = ViewFilter::Completed;
            tree_.SelectItem(ti_finished_);
            RebuildList();
            return true;
        case IDM_VIEW_SCHEDULED:
            current_view_ = ViewFilter::Scheduled;
            tree_.SelectItem(ti_scheduled_);
            RebuildList();
            return true;
        case IDM_VIEW_TOGGLE_TREE: {
            show_tree_ = !show_tree_;
            CheckMenuItem(menubar_, IDM_VIEW_TOGGLE_TREE, MF_BYCOMMAND | (show_tree_ ? MF_CHECKED : MF_UNCHECKED));
            RECT rc{}; GetClientRect(hwnd_, &rc);
            LayoutControls(rc.right - rc.left, rc.bottom - rc.top);
            return true;
        }
        case IDM_VIEW_TOGGLE_GRAPH: {
            show_graph_ = !show_graph_;
            CheckMenuItem(menubar_, IDM_VIEW_TOGGLE_GRAPH, MF_BYCOMMAND | (show_graph_ ? MF_CHECKED : MF_UNCHECKED));
            RECT rc{}; GetClientRect(hwnd_, &rc);
            LayoutControls(rc.right - rc.left, rc.bottom - rc.top);
            return true;
        }
        case IDM_VIEW_DROP_BASKET:
            ToggleDropBasket(!show_drop_basket_, true);
            return true;
        case IDM_VIEW_REFRESH:
            RefreshAllViews();
            return true;

        case IDM_THEME_LIGHT:
            ApplyTheme("light", true);
            return true;
        case IDM_THEME_DARK:
            ApplyTheme("dark", true);
            return true;
        case IDM_THEME_OCEAN:
            ApplyTheme("ocean", true);
            return true;
        case IDM_THEME_EMERALD:
            ApplyTheme("emerald", true);
            return true;

        case IDM_OPTIONS:
            ShowOptionsDialog();
            return true;
        case IDM_CHECK_UPDATES:
            CheckForUpdatesAsync(true);
            return true;
        case IDM_ABOUT:
            ShowAboutDialog();
            return true;
        case IDM_PRIVACY:
            win32::open_with_shell(L"https://github.com/Harry2210/Syntax-Downloader/blob/main/PRIVACY.md");
            return true;
        default:
            if (id >= IDM_MOVE_QUEUE_BASE && id < IDM_MOVE_QUEUE_BASE + 32) {
                auto queues = engine_.get_queues();
                size_t qi = static_cast<size_t>(id - IDM_MOVE_QUEUE_BASE);
                if (qi < queues.size()) {
                    for (const auto& d : SelectedDownloads()) {
                        engine_.move_to_queue(d.id, queues[qi].name);
                    }
                    RefreshAllViews();
                }
                return true;
            }
            break;
    }
    return false;
}

LRESULT CMainFrame::HandleListCustomDraw(NMLVCUSTOMDRAW* cd) {
    switch (cd->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
            return CDRF_NOTIFYITEMDRAW;
        case CDDS_ITEMPREPAINT:
            return CDRF_NOTIFYSUBITEMDRAW;
        case CDDS_ITEMPREPAINT | CDDS_SUBITEM: {
            int row = static_cast<int>(cd->nmcd.dwItemSpec);
            if (row < 0 || row >= static_cast<int>(visible_items_.size())) return CDRF_DODEFAULT;

            bool selected = (ListView_GetItemState(list_.hwnd(), row, LVIS_SELECTED) & LVIS_SELECTED) != 0;
            COLORREF bg = selected
                ? theme_.list_sel_bg
                : ((row % 2 == 1) ? theme_.list_alt_bg : theme_.list_bg);
            COLORREF fg = selected ? theme_.list_sel_fg : theme_.text;
            cd->clrTextBk = bg;
            cd->clrText = fg;

            if (cd->iSubItem != 1) {
                return CDRF_NEWFONT;
            }

            const auto& dl = visible_items_[static_cast<size_t>(row)];
            RECT sub_rc{};
            ListView_GetSubItemRect(list_.hwnd(), row, 1, LVIR_BOUNDS, &sub_rc);
            HDC hdc = cd->nmcd.hdc;

            HBRUSH bg_br = CreateSolidBrush(bg);
            FillRect(hdc, &sub_rc, bg_br);
            DeleteObject(bg_br);

            // Progress bar along bottom of Status cell
            RECT bar_rc = sub_rc;
            bar_rc.left += 4;
            bar_rc.right -= 4;
            bar_rc.top = bar_rc.bottom - 6;
            bar_rc.bottom -= 2;
            if (bar_rc.right > bar_rc.left && bar_rc.bottom > bar_rc.top) {
                HBRUSH track_br = CreateSolidBrush(theme_.progress_track);
                FillRect(hdc, &bar_rc, track_br);
                DeleteObject(track_br);

                double pct = std::clamp(dl.progress, 0.0, 100.0);
                if (dl.status == "complete" || dl.status == "error") pct = 100.0;
                int fill_w = static_cast<int>(static_cast<double>(bar_rc.right - bar_rc.left) * (pct / 100.0));
                if (fill_w > 0) {
                    RECT fill_rc = bar_rc;
                    fill_rc.right = fill_rc.left + fill_w;
                    COLORREF bar_col = theme_.progress_dl;
                    if (dl.status == "complete") bar_col = theme_.progress_ok;
                    else if (dl.status == "paused") bar_col = theme_.progress_pause;
                    else if (dl.status == "error") bar_col = theme_.progress_err;
                    else if (dl.status == "cancelled") bar_col = theme_.progress_stop;
                    HBRUSH fill_br = CreateSolidBrush(bar_col);
                    FillRect(hdc, &fill_rc, fill_br);
                    DeleteObject(fill_br);
                }
            }

            RECT txt_rc = sub_rc;
            txt_rc.left += 5;
            txt_rc.right -= 5;
            txt_rc.bottom -= 7;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, fg);
            std::wstring label = FormatStatusText(dl);
            DrawTextW(hdc, label.c_str(), static_cast<int>(label.size()), &txt_rc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            return CDRF_SKIPDEFAULT;
        }
        default:
            return CDRF_DODEFAULT;
    }
}

LRESULT CMainFrame::OnNotify(NMHDR* nm) {
    if (!nm) return 0;
    if (nm->idFrom == IDC_TOOLBAR && nm->code == NM_CUSTOMDRAW && theme_.is_dark) {
        auto* tb = reinterpret_cast<NMTBCUSTOMDRAW*>(nm);
        if (tb->nmcd.dwDrawStage == CDDS_PREPAINT) {
            if (frame_brush_) FillRect(tb->nmcd.hdc, &tb->nmcd.rc, frame_brush_);
            return CDRF_NOTIFYITEMDRAW;
        }
        if (tb->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
            tb->clrText = theme_.text;
            tb->clrBtnFace = theme_.panel_bg;
            return TBCDRF_USECDCOLORS;
        }
        return CDRF_DODEFAULT;
    }
    if (nm->idFrom == IDC_TREE && nm->code == TVN_SELCHANGEDW) {
        auto* tv = reinterpret_cast<NMTREEVIEWW*>(nm);
        LPARAM param = tv->itemNew.lParam;
        if (param >= 100) {
            size_t qi = static_cast<size_t>(param - 100);
            if (qi < tree_queue_names_.size()) {
                selected_queue_name_ = tree_queue_names_[qi];
                current_view_ = ViewFilter::MainQueue;
                if (list_.is_valid()) RebuildList();
            }
        } else if (param >= 0) {
            current_view_ = static_cast<ViewFilter>(param);
            if (list_.is_valid()) RebuildList();
        }
        return 0;
    }
    if (nm->idFrom == IDC_LIST) {
        if (nm->code == NM_CUSTOMDRAW) {
            return HandleListCustomDraw(reinterpret_cast<NMLVCUSTOMDRAW*>(nm));
        }
        if (nm->code == LVN_COLUMNCLICK) {
            auto* lvn = reinterpret_cast<NMLISTVIEW*>(nm);
            auto clicked = static_cast<SortColumn>(lvn->iSubItem);
            if (sort_col_ == clicked) {
                sort_dir_ = -sort_dir_;
            } else {
                sort_col_ = clicked;
                sort_dir_ = (clicked == SortColumn::DateAdded || clicked == SortColumn::Size || clicked == SortColumn::Speed) ? -1 : 1;
            }
            RebuildList();
            return 0;
        }
        if (nm->code == NM_DBLCLK) {
            OpenSelectedFile();
            return 0;
        }
        if (nm->code == NM_RCLICK) {
            POINT pt{};
            GetCursorPos(&pt);
            POINT client_pt = pt;
            ScreenToClient(list_.hwnd(), &client_pt);
            int hit = list_.HitTestRow(client_pt);
            if (hit >= 0) {
                if ((ListView_GetItemState(list_.hwnd(), hit, LVIS_SELECTED) & LVIS_SELECTED) == 0) {
                    list_.ClearSelection();
                    list_.SelectRow(hit);
                }
                ShowContextMenu(pt);
            }
            return 0;
        }
    }
    if (nm->idFrom == IDC_STATUSBAR && nm->code == NM_CLICK) {
        auto* nmm = reinterpret_cast<NMMOUSE*>(nm);
        if (nmm->dwItemSpec == 2) {
            CheckForUpdatesAsync(true);
        }
        return 0;
    }
    return 0;
}

bool CMainFrame::OnCloseRequested() {
    if (!force_quit_ && engine_.get_settings().get("closeToTray").as_bool(true)) {
        ShowWindow(SW_HIDE);
        return false;
    }
    return true;
}

LRESULT CMainFrame::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (tray_.taskbar_created_msg() != 0 && msg == tray_.taskbar_created_msg()) {
        tray_.recreate();
        return 0;
    }

    switch (msg) {
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = ScaleDpi(800, hwnd_);
            mmi->ptMinTrackSize.y = ScaleDpi(500, hwnd_);
            return 0;
        }
        case WM_APP_DRAIN_EVENTS:
            DrainEvents();
            return 0;

        case WM_APP_DROPPED_URLS: {
            auto* urls = reinterpret_cast<std::vector<std::string>*>(lp);
            if (urls) {
                HandleDroppedUrls(*urls);
                delete urls;
            }
            return 0;
        }

        case WM_DROPFILES: {
            HDROP hdrop = reinterpret_cast<HDROP>(wp);
            HandleDroppedFiles(hdrop);
            DragFinish(hdrop);
            return 0;
        }

        case WM_ERASEBKGND:
            if (frame_brush_) {
                RECT rc{};
                GetClientRect(hwnd_, &rc);
                FillRect(reinterpret_cast<HDC>(wp), &rc, frame_brush_);
                return 1;
            }
            break;

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, theme_.text);
            SetBkColor(hdc, theme_.frame_bg);
            return reinterpret_cast<LRESULT>(frame_brush_ ? frame_brush_ : GetSysColorBrush(COLOR_BTNFACE));
        }

        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, theme_.text);
            SetBkColor(hdc, theme_.list_bg);
            return reinterpret_cast<LRESULT>(list_brush_ ? list_brush_ : GetSysColorBrush(COLOR_WINDOW));
        }

        case WM_INITMENUPOPUP:
            if (reinterpret_cast<HMENU>(wp) == speed_menu_) {
                UpdateSpeedMenuChecks();
                return 0;
            }
            if (reinterpret_cast<HMENU>(wp) == theme_menu_) {
                UpdateThemeMenuChecks();
                return 0;
            }
            break;

        case WM_TIMER:
            if (wp == kSpeedTimerId) {
                auto synced = engine_.sync_active_speeds();
                for (const auto& d : synced) {
                    UpdateRowInPlace(d);
                    if (auto pit = progress_dlgs_.find(d.id); pit != progress_dlgs_.end() && pit->second) {
                        pit->second->UpdateSnapshot(d);
                    }
                }
                uint64_t spd = engine_.active_download_speed();
                size_t act = engine_.active_download_count();
                drop_basket_.UpdateStats(spd, act);
                speed_graph_.PushSample(spd);
                std::wstring txt = L"Speed: " + utf8_to_wide(format_speed(spd));
                ::SetWindowTextW(lbl_stats_title_, txt.c_str());
                UpdateStatsAndStatusBar();
                ShowPendingUpdateIfReady();
            } else if (wp == kAutoUpdateTimerId) {
                KillTimer(kAutoUpdateTimerId);
                CheckForUpdatesAsync(false);
            } else if (wp == kPeriodicUpdateTimerId) {
                if (engine_.get_settings().get("autoCheckUpdates").as_bool(true)) {
                    CheckForUpdatesAsync(false);
                }
            }
            return 0;

        case WM_CLIPBOARDUPDATE: {
            if (!engine_.get_settings().get("clipboardMonitoring").as_bool(true)) return 0;
            auto url_opt = clipboard_.on_clipboard_update();
            if (!url_opt) return 0;
            // Suppress if URL already exists in downloads
            for (const auto& d : engine_.get_downloads()) {
                if (d.url == *url_opt) return 0;
            }
            RestoreAndFocus();
            ShowAddDialog(*url_opt, false);
            return 0;
        }

        case win32::TrayIcon::kCallbackMsg:
            if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
                RestoreAndFocus();
            } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                tray_.show_context_menu();
            }
            return 0;

        case WM_SETCURSOR:
            if (show_tree_ && LOWORD(lp) == HTCLIENT) {
                POINT pt{};
                GetCursorPos(&pt);
                ScreenToClient(hwnd_, &pt);
                int pad = ScaleDpi(4, hwnd_);
                if (pt.x >= pad + tree_width_ && pt.x <= pad + tree_width_ + ScaleDpi(6, hwnd_)) {
                    SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                    return TRUE;
                }
            }
            break;

        case WM_LBUTTONDOWN:
            if (show_tree_) {
                int x = GET_X_LPARAM(lp);
                int pad = ScaleDpi(4, hwnd_);
                if (x >= pad + tree_width_ && x <= pad + tree_width_ + ScaleDpi(6, hwnd_)) {
                    dragging_splitter_ = true;
                    SetCapture(hwnd_);
                    return 0;
                }
            }
            break;

        case WM_MOUSEMOVE:
            if (dragging_splitter_) {
                int x = GET_X_LPARAM(lp);
                int pad = ScaleDpi(4, hwnd_);
                tree_width_ = x - pad;
                RECT rc{}; GetClientRect(hwnd_, &rc);
                LayoutControls(rc.right - rc.left, rc.bottom - rc.top);
                return 0;
            }
            break;

        case WM_LBUTTONUP:
            if (dragging_splitter_) {
                dragging_splitter_ = false;
                ReleaseCapture();
                return 0;
            }
            break;

        case WM_DESTROY:
            SaveWindowPreferences();
            progress_dlgs_.clear();
            if (drop_basket_.is_valid()) DestroyWindow(drop_basket_.hwnd());
            if (drop_target_) {
                RevokeDragDrop(hwnd_);
                drop_target_->Release();
                drop_target_ = nullptr;
            }
            KillTimer(kSpeedTimerId);
            KillTimer(kAutoUpdateTimerId);
            KillTimer(kPeriodicUpdateTimerId);
            clipboard_.detach();
            tray_.destroy();
            engine_.stop_all_services();
            break;

        default:
            break;
    }
    return CFrameWnd::WndProc(msg, wp, lp);
}

} // namespace sdl::ui
