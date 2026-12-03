#define NOMINMAX
#include "ui/progress_dialog.hpp"
#include "core/utf8.hpp"
#include "win32/win32_file.hpp"

#include <algorithm>
#include <cmath>

namespace sdl::ui {

namespace {
constexpr int IDC_PROG_PAUSE = 4101;
constexpr int IDC_PROG_CANCEL = 4102;
constexpr int IDC_PROG_FOLDER = 4103;
constexpr int IDC_PROG_CLOSE = 4104;
constexpr const wchar_t* kProgClass = L"SyntaxDownloaderProgressWnd";
} // namespace

CDownloadProgressDlg::CDownloadProgressDlg(engine::DownloadEngine& engine, std::string download_id, const UiTheme& theme)
    : engine_(engine), id_(std::move(download_id)), theme_(theme) {}

CDownloadProgressDlg::~CDownloadProgressDlg() {
    if (hwnd_ && IsWindow(hwnd_)) DestroyWindow(hwnd_);
    if (font_) DeleteObject(font_);
    if (bold_font_) DeleteObject(bold_font_);
    if (bg_brush_) DeleteObject(bg_brush_);
}

bool CDownloadProgressDlg::CreateModeless(HWND parent, HINSTANCE inst) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &CWnd::StaticWndProc;
        wc.hInstance = inst;
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP_ICON));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = kProgClass;
        RegisterClassExW(&wc);
        registered = true;
    }

    int w = ScaleDpi(470, parent);
    int h = ScaleDpi(268, parent);
    int x = std::max(40, (GetSystemMetrics(SM_CXSCREEN) - w) / 2);
    int y = std::max(40, (GetSystemMetrics(SM_CYSCREEN) - h) / 2);

    if (!CreateEx(0, kProgClass, L"Download Progress",
                  WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
                  x, y, w, h, parent, nullptr, inst)) {
        return false;
    }

    font_ = CreateUiFont(9, false);
    bold_font_ = CreateUiFont(9, true);
    bg_brush_ = CreateSolidBrush(theme_.frame_bg);
    apply_window_dark_titlebar(hwnd_, theme_.is_dark);

    auto make_lbl = [&](const wchar_t* txt, int lx, int ly, int lw, int lh, bool bold = false) {
        HWND c = CreateWindowExW(0, L"STATIC", txt, WS_CHILD | WS_VISIBLE | SS_LEFT | SS_PATHELLIPSIS,
                                 ScaleDpi(lx, hwnd_), ScaleDpi(ly, hwnd_), ScaleDpi(lw, hwnd_), ScaleDpi(lh, hwnd_),
                                 hwnd_, nullptr, inst, nullptr);
        ::SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(bold ? bold_font_ : font_), TRUE);
        return c;
    };
    auto make_btn = [&](const wchar_t* txt, int bx, int by, int bw, int bh, int id) {
        HWND c = CreateWindowExW(0, L"BUTTON", txt, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                 ScaleDpi(bx, hwnd_), ScaleDpi(by, hwnd_), ScaleDpi(bw, hwnd_), ScaleDpi(bh, hwnd_),
                                 hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
        ::SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        return c;
    };

    lbl_file_ = make_lbl(L"Preparing download...", 14, 12, 428, 18, true);
    lbl_url_ = make_lbl(L"", 14, 32, 428, 16);
    lbl_status_ = make_lbl(L"Status: Connecting...", 14, 56, 220, 18);
    lbl_size_ = make_lbl(L"Size: -", 242, 56, 200, 18);
    lbl_speed_ = make_lbl(L"Speed: 0 KB/s", 14, 78, 220, 18);
    lbl_eta_ = make_lbl(L"Time left: --:--:--", 242, 78, 200, 18);

    pb_total_ = CreateWindowExW(0, PROGRESS_CLASSW, nullptr, WS_CHILD | WS_VISIBLE | PBS_SMOOTH,
                                ScaleDpi(14, hwnd_), ScaleDpi(104, hwnd_), ScaleDpi(428, hwnd_), ScaleDpi(20, hwnd_),
                                hwnd_, nullptr, inst, nullptr);
    ::SendMessageW(pb_total_, PBM_SETRANGE, 0, MAKELPARAM(0, 1000));

    make_lbl(L"Segments map:", 14, 132, 160, 16);
    seg_strip_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", nullptr, WS_CHILD | WS_VISIBLE | SS_OWNERDRAW,
                                 ScaleDpi(14, hwnd_), ScaleDpi(150, hwnd_), ScaleDpi(428, hwnd_), ScaleDpi(28, hwnd_),
                                 hwnd_, nullptr, inst, nullptr);
    SetWindowSubclass(seg_strip_, &CDownloadProgressDlg::StripProc, 1, reinterpret_cast<DWORD_PTR>(this));

    btn_pause_ = make_btn(L"Pause", 14, 190, 96, 26, IDC_PROG_PAUSE);
    btn_cancel_ = make_btn(L"Cancel", 118, 190, 96, 26, IDC_PROG_CANCEL);
    btn_folder_ = make_btn(L"Open Folder", 222, 190, 106, 26, IDC_PROG_FOLDER);
    btn_close_ = make_btn(L"Hide", 346, 190, 96, 26, IDC_PROG_CLOSE);

    if (auto cur = engine_.get_download(id_)) {
        UpdateSnapshot(*cur);
    }
    return true;
}

void CDownloadProgressDlg::SetTheme(const UiTheme& theme) {
    theme_ = theme;
    if (bg_brush_) DeleteObject(bg_brush_);
    bg_brush_ = CreateSolidBrush(theme_.frame_bg);
    if (is_valid()) {
        apply_window_dark_titlebar(hwnd_, theme_.is_dark);
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
    }
}

void CDownloadProgressDlg::UpdateSnapshot(const engine::Download& dl) {
    dl_ = dl;
    if (is_valid()) RefreshControls();
}

void CDownloadProgressDlg::RefreshControls() {
    SetWindowTextW(L"Download Progress - " + utf8_to_wide(dl_.filename));
    ::SetWindowTextW(lbl_file_, utf8_to_wide(dl_.filename).c_str());
    ::SetWindowTextW(lbl_url_, utf8_to_wide(dl_.url).c_str());

    int pct = static_cast<int>(std::clamp(std::lround(dl_.progress), 0L, 100L));
    std::wstring st = L"Status: " + utf8_to_wide(dl_.stage.empty() ? dl_.status : dl_.stage) +
                      L" (" + std::to_wstring(pct) + L"%)";
    if (dl_.status == "error" && dl_.error) st = L"Error: " + utf8_to_wide(*dl_.error);
    ::SetWindowTextW(lbl_status_, st.c_str());

    std::wstring sz = L"Downloaded: " + utf8_to_wide(format_bytes(dl_.downloaded_size));
    if (dl_.total_size > 0) sz += L" / " + utf8_to_wide(format_bytes(dl_.total_size));
    ::SetWindowTextW(lbl_size_, sz.c_str());

    ::SetWindowTextW(lbl_speed_, (L"Speed: " + utf8_to_wide(format_speed(dl_.speed))).c_str());
    std::string eta = (dl_.total_size > dl_.downloaded_size && dl_.speed > 0)
        ? format_eta(dl_.total_size - dl_.downloaded_size, dl_.speed)
        : "--:--:--";
    ::SetWindowTextW(lbl_eta_, (L"Time left: " + utf8_to_wide(eta)).c_str());

    int pos = static_cast<int>(std::clamp(dl_.progress * 10.0, 0.0, 1000.0));
    ::SendMessageW(pb_total_, PBM_SETPOS, static_cast<WPARAM>(pos), 0);

    bool is_done = (dl_.status == "complete");
    bool can_resume = (dl_.status == "paused" || dl_.status == "error" ||
                       dl_.status == "cancelled");
    ::SetWindowTextW(btn_pause_, can_resume ? L"Resume" : L"Pause");
    ::EnableWindow(btn_pause_, is_done ? FALSE : TRUE);
    ::EnableWindow(btn_cancel_, is_done ? FALSE : TRUE);
    ::InvalidateRect(seg_strip_, nullptr, TRUE);
}

void CDownloadProgressDlg::PaintSegmentStrip(HDC hdc, RECT rc) {
    HBRUSH bg = CreateSolidBrush(theme_.progress_track);
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 2 || h <= 2) return;

    if (dl_.total_size == 0 || dl_.segments.empty()) {
        double pct = std::clamp(dl_.progress / 100.0, 0.0, 1.0);
        int fw = static_cast<int>(static_cast<double>(w) * pct);
        if (fw > 0) {
            RECT fr{rc.left, rc.top, rc.left + fw, rc.bottom};
            HBRUSH fb = CreateSolidBrush(dl_.status == "complete" ? theme_.progress_ok : theme_.progress_dl);
            FillRect(hdc, &fr, fb);
            DeleteObject(fb);
        }
        return;
    }

    HBRUSH fill_br = CreateSolidBrush(dl_.status == "complete" ? theme_.progress_ok : theme_.progress_dl);
    HPEN div_pen = CreatePen(PS_SOLID, 1, theme_.list_bg);
    HGDIOBJ old_p = SelectObject(hdc, div_pen);
    for (const auto& seg : dl_.segments) {
        double x0 = static_cast<double>(seg.start) / static_cast<double>(dl_.total_size);
        double x1 = static_cast<double>(seg.start + seg.downloaded) / static_cast<double>(dl_.total_size);
        int px0 = rc.left + static_cast<int>(x0 * w);
        int px1 = rc.left + static_cast<int>(std::clamp(x1, 0.0, 1.0) * w);
        if (px1 > px0) {
            RECT sr{px0, rc.top, px1, rc.bottom};
            FillRect(hdc, &sr, fill_br);
        }
        if (px0 > rc.left && px0 < rc.right) {
            MoveToEx(hdc, px0, rc.top, nullptr);
            LineTo(hdc, px0, rc.bottom);
        }
    }
    SelectObject(hdc, old_p);
    DeleteObject(div_pen);
    DeleteObject(fill_br);
}

LRESULT CALLBACK CDownloadProgressDlg::StripProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR uid, DWORD_PTR data) {
    auto* self = reinterpret_cast<CDownloadProgressDlg*>(data);
    if (msg == WM_PAINT && self) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        self->PaintSegmentStrip(hdc, rc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, &CDownloadProgressDlg::StripProc, uid);
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

LRESULT CDownloadProgressDlg::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            if (bg_brush_) {
                RECT rc{}; GetClientRect(hwnd_, &rc);
                FillRect(reinterpret_cast<HDC>(wp), &rc, bg_brush_);
                return 1;
            }
            break;
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetTextColor(hdc, theme_.text);
            SetBkColor(hdc, theme_.frame_bg);
            return reinterpret_cast<LRESULT>(bg_brush_ ? bg_brush_ : GetSysColorBrush(COLOR_BTNFACE));
        }
        case WM_COMMAND: {
            WORD id = LOWORD(wp);
            if (id == IDC_PROG_PAUSE) {
                if (dl_.status == "paused" || dl_.status == "error" ||
                    dl_.status == "cancelled") engine_.resume_download(id_);
                else engine_.pause_download(id_);
                if (auto cur = engine_.get_download(id_)) UpdateSnapshot(*cur);
                return 0;
            }
            if (id == IDC_PROG_CANCEL) {
                engine_.cancel_download(id_);
                if (auto cur = engine_.get_download(id_)) UpdateSnapshot(*cur);
                return 0;
            }
            if (id == IDC_PROG_FOLDER) {
                std::wstring full = win32::join_path(utf8_to_wide(dl_.save_dir), utf8_to_wide(dl_.filename));
                if (win32::file_exists(full)) {
                    std::wstring args = L"/select,\"" + full + L"\"";
                    ShellExecuteW(hwnd_, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
                } else {
                    win32::open_with_shell(utf8_to_wide(dl_.save_dir));
                }
                return 0;
            }
            if (id == IDC_PROG_CLOSE) {
                ShowWindow(SW_HIDE);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            ShowWindow(SW_HIDE);
            return 0;
        default:
            break;
    }
    return DefProc(msg, wp, lp);
}

} // namespace sdl::ui
