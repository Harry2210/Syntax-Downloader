#define NOMINMAX
#include "ui/mfc_win32.hpp"

#include <commdlg.h>
#include <shlobj.h>

#include <algorithm>

namespace sdl::ui {

CWnd::~CWnd() {
    if (hwnd_ && subclassed_) {
        RemoveWindowSubclass(hwnd_, StaticSubclassProc, reinterpret_cast<UINT_PTR>(this));
    }
    hwnd_ = nullptr;
}

bool CWnd::CreateEx(DWORD ex_style, const wchar_t* class_name, const wchar_t* title,
                    DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu_or_id, HINSTANCE inst) {
    HWND created = CreateWindowExW(ex_style, class_name, title, style, x, y, w, h, parent, menu_or_id, inst, this);
    if (!created) return false;
    hwnd_ = created;
    return true;
}

bool CWnd::SubclassControl(HWND ctrl_hwnd) {
    if (!ctrl_hwnd) return false;
    hwnd_ = ctrl_hwnd;
    subclassed_ = SetWindowSubclass(ctrl_hwnd, StaticSubclassProc,
                                    reinterpret_cast<UINT_PTR>(this),
                                    reinterpret_cast<DWORD_PTR>(this)) == TRUE;
    return subclassed_;
}

void CWnd::ShowWindow(int cmd) const {
    if (hwnd_) ::ShowWindow(hwnd_, cmd);
}

void CWnd::MoveWindow(int x, int y, int w, int h, bool repaint) const {
    if (hwnd_) ::MoveWindow(hwnd_, x, y, w, h, repaint ? TRUE : FALSE);
}

void CWnd::SetFont(HFONT font, bool redraw) const {
    if (hwnd_) ::SendMessageW(hwnd_, WM_SETFONT, reinterpret_cast<WPARAM>(font), redraw ? TRUE : FALSE);
}

void CWnd::SetWindowTextW(const std::wstring& text) const {
    if (hwnd_) ::SetWindowTextW(hwnd_, text.c_str());
}

std::wstring CWnd::GetWindowTextW() const {
    if (!hwnd_) return {};
    int len = ::GetWindowTextLengthW(hwnd_);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
    int copied = ::GetWindowTextW(hwnd_, buf.data(), len + 1);
    buf.resize(static_cast<size_t>(std::max(0, copied)));
    return buf;
}

void CWnd::EnableWindow(bool enable) const {
    if (hwnd_) ::EnableWindow(hwnd_, enable ? TRUE : FALSE);
}

void CWnd::Invalidate(bool erase) const {
    if (hwnd_) ::InvalidateRect(hwnd_, nullptr, erase ? TRUE : FALSE);
}

UINT_PTR CWnd::SetTimer(UINT_PTR id, UINT elapse_ms) const {
    return hwnd_ ? ::SetTimer(hwnd_, id, elapse_ms, nullptr) : 0;
}

void CWnd::KillTimer(UINT_PTR id) const {
    if (hwnd_) ::KillTimer(hwnd_, id);
}

LRESULT CWnd::SendMessage(UINT msg, WPARAM wp, LPARAM lp) const {
    return hwnd_ ? ::SendMessageW(hwnd_, msg, wp, lp) : 0;
}

BOOL CWnd::PostMessage(UINT msg, WPARAM wp, LPARAM lp) const {
    return hwnd_ ? ::PostMessageW(hwnd_, msg, wp, lp) : FALSE;
}

int CWnd::ScaleDpi(int px, HWND hwnd) {
    UINT dpi = 96;
    static auto pGetDpiForWindow = reinterpret_cast<UINT(WINAPI*)(HWND)>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    static auto pGetDpiForSystem = reinterpret_cast<UINT(WINAPI*)()>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem"));
    if (hwnd && pGetDpiForWindow) {
        dpi = pGetDpiForWindow(hwnd);
    } else if (pGetDpiForSystem) {
        dpi = pGetDpiForSystem();
    } else {
        HDC hdc = GetDC(hwnd);
        if (hdc) {
            dpi = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
            ReleaseDC(hwnd, hdc);
        }
    }
    if (dpi == 0) dpi = 96;
    return MulDiv(px, static_cast<int>(dpi), 96);
}

HFONT CWnd::CreateUiFont(int pt_size, bool bold) {
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
        LOGFONTW lf = ncm.lfMessageFont;
        HDC hdc = GetDC(nullptr);
        int log_py = hdc ? GetDeviceCaps(hdc, LOGPIXELSY) : 96;
        if (hdc) ReleaseDC(nullptr, hdc);
        lf.lfHeight = -MulDiv(pt_size, log_py, 72);
        lf.lfWeight = bold ? FW_SEMIBOLD : FW_NORMAL;
        return CreateFontIndirectW(&lf);
    }
    return CreateFontW(-MulDiv(pt_size, 96, 72), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL,
                       FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

LRESULT CWnd::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    return DefProc(msg, wp, lp);
}

LRESULT CWnd::DefProc(UINT msg, WPARAM wp, LPARAM lp) {
    if (subclassed_) {
        return DefSubclassProc(hwnd_, msg, wp, lp);
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

LRESULT CALLBACK CWnd::StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    CWnd* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<CWnd*>(cs->lpCreateParams);
        if (self) {
            self->hwnd_ = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
    } else {
        self = reinterpret_cast<CWnd*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        LRESULT res = self->WndProc(msg, wp, lp);
        if (msg == WM_NCDESTROY) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            self->hwnd_ = nullptr;
        }
        return res;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK CWnd::StaticSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                          UINT_PTR subclass_id, DWORD_PTR ref_data) {
    auto* self = reinterpret_cast<CWnd*>(ref_data);
    if (self) {
        self->hwnd_ = hwnd;
        LRESULT res = self->WndProc(msg, wp, lp);
        if (msg == WM_NCDESTROY) {
            RemoveWindowSubclass(hwnd, StaticSubclassProc, subclass_id);
            self->subclassed_ = false;
            self->hwnd_ = nullptr;
        }
        return res;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// ── CFrameWnd ─────────────────────────────────────────────────────────────────

bool CFrameWnd::CreateFrame(HINSTANCE inst, const wchar_t* class_name, const std::wstring& title,
                            int w, int h, HMENU menu) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = reinterpret_cast<WNDPROC>(&CWnd::StaticWndProc);
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP_ICON));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = class_name;
    RegisterClassExW(&wc);

    int scaled_w = ScaleDpi(w);
    int scaled_h = ScaleDpi(h);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - scaled_w) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - scaled_h) / 2;

    return CreateEx(0, class_name, title.c_str(),
                    WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                    std::max(0, sx), std::max(0, sy), scaled_w, scaled_h,
                    nullptr, menu, inst);
}

int CFrameWnd::RunMessageLoop() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (accel_ && TranslateAcceleratorW(hwnd_, accel_, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

LRESULT CFrameWnd::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            OnCreate();
            return 0;
        case WM_SIZE:
            OnSize(LOWORD(lp), HIWORD(lp));
            return 0;
        case WM_COMMAND:
            if (OnCommand(LOWORD(wp), HIWORD(wp), reinterpret_cast<HWND>(lp))) return 0;
            break;
        case WM_NOTIFY:
            return OnNotify(reinterpret_cast<NMHDR*>(lp));
        case WM_CLOSE:
            if (!OnCloseRequested()) return 0;
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefProc(msg, wp, lp);
}

// ── CDialog ───────────────────────────────────────────────────────────────────

INT_PTR CDialog::DoModal(HWND parent, HINSTANCE inst, const std::wstring& title, int width_px, int height_px) {
    static const wchar_t* kDlgClass = L"SyntaxDownloaderDialogClass";
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = reinterpret_cast<WNDPROC>(&CWnd::StaticWndProc);
        wc.hInstance = inst;
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP_ICON));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = kDlgClass;
        RegisterClassExW(&wc);
        registered = true;
    }

    result_ = IDCANCEL;
    closed_ = false;
    font_ = CreateUiFont(9, false);
    bold_font_ = CreateUiFont(9, true);

    int w = ScaleDpi(width_px, parent);
    int h = ScaleDpi(height_px, parent);
    RECT prc{};
    if (parent && GetWindowRect(parent, &prc)) {
        int px = prc.left + ((prc.right - prc.left) - w) / 2;
        int py = prc.top + ((prc.bottom - prc.top) - h) / 2;
        CreateEx(WS_EX_DLGMODALFRAME, kDlgClass, title.c_str(),
                 WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN,
                 std::max(0, px), std::max(0, py), w, h, parent, nullptr, inst);
    } else {
        int px = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
        int py = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
        CreateEx(WS_EX_DLGMODALFRAME, kDlgClass, title.c_str(),
                 WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN,
                 std::max(0, px), std::max(0, py), w, h, parent, nullptr, inst);
    }

    if (!hwnd_) {
        if (font_) DeleteObject(font_);
        if (bold_font_) DeleteObject(bold_font_);
        return IDCANCEL;
    }

    OnInitDialog();
    if (parent) ::EnableWindow(parent, FALSE);

    MSG msg{};
    while (!closed_ && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (IsDialogMessageW(hwnd_, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (parent) {
        ::EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
    }
    if (hwnd_) DestroyWindow(hwnd_);
    if (font_) { DeleteObject(font_); font_ = nullptr; }
    if (bold_font_) { DeleteObject(bold_font_); bold_font_ = nullptr; }
    return result_;
}

void CDialog::EndDialog(int result) {
    result_ = result;
    closed_ = true;
    PostMessage(WM_NULL, 0, 0);
}

LRESULT CDialog::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_COMMAND: {
            WORD id = LOWORD(wp);
            if (OnCommand(id, HIWORD(wp), reinterpret_cast<HWND>(lp))) return 0;
            if (id == IDOK) { EndDialog(IDOK); return 0; }
            if (id == IDCANCEL) { EndDialog(IDCANCEL); return 0; }
            break;
        }
        case WM_NOTIFY:
            return OnNotify(reinterpret_cast<NMHDR*>(lp));
        case WM_CLOSE:
            EndDialog(IDCANCEL);
            return 0;
        default:
            break;
    }
    return DefProc(msg, wp, lp);
}

HWND CDialog::CreateLabel(const std::wstring& text, int x, int y, int w, int h, int id, DWORD extra) {
    HWND ctrl = CreateWindowExW(0, L"STATIC", text.c_str(),
                                WS_CHILD | WS_VISIBLE | SS_LEFT | extra,
                                ScaleDpi(x, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(w, hwnd_), ScaleDpi(h, hwnd_),
                                hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    return ctrl;
}

HWND CDialog::CreateEdit(const std::wstring& text, int x, int y, int w, int h, int id, DWORD extra) {
    HWND ctrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(),
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | extra,
                                ScaleDpi(x, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(w, hwnd_), ScaleDpi(h, hwnd_),
                                hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    return ctrl;
}

HWND CDialog::CreateButton(const std::wstring& text, int x, int y, int w, int h, int id, bool is_default) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | (is_default ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
    HWND ctrl = CreateWindowExW(0, L"BUTTON", text.c_str(), style,
                                ScaleDpi(x, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(w, hwnd_), ScaleDpi(h, hwnd_),
                                hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    return ctrl;
}

HWND CDialog::CreateCheckBox(const std::wstring& text, int x, int y, int w, int h, int id, bool checked) {
    HWND ctrl = CreateWindowExW(0, L"BUTTON", text.c_str(),
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                ScaleDpi(x, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(w, hwnd_), ScaleDpi(h, hwnd_),
                                hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    ::SendMessageW(ctrl, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
    return ctrl;
}

HWND CDialog::CreateGroupBox(const std::wstring& text, int x, int y, int w, int h, int id) {
    HWND ctrl = CreateWindowExW(0, L"BUTTON", text.c_str(),
                                WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                ScaleDpi(x, hwnd_), ScaleDpi(y, hwnd_), ScaleDpi(w, hwnd_), ScaleDpi(h, hwnd_),
                                hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                GetModuleHandleW(nullptr), nullptr);
    ::SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(bold_font_), TRUE);
    return ctrl;
}

// ── Control Wrappers ──────────────────────────────────────────────────────────

bool CToolBar::Create(HWND parent, HINSTANCE inst, int id) {
    HWND h = CreateWindowExW(
        0, TOOLBARCLASSNAMEW, nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS |
        TBSTYLE_FLAT | TBSTYLE_LIST | TBSTYLE_TOOLTIPS | CCS_NODIVIDER | CCS_NORESIZE,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (!h) return false;
    hwnd_ = h;
    ::SendMessageW(hwnd_, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    ::SendMessageW(hwnd_, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS);
    return true;
}

void CToolBar::SetImageList(HIMAGELIST himl) {
    ::SendMessageW(hwnd_, TB_SETIMAGELIST, 0, reinterpret_cast<LPARAM>(himl));
}

void CToolBar::AddButton(int cmd_id, int img_index, const std::wstring& text, const std::wstring&) {
    TBBUTTON btn{};
    btn.iBitmap = img_index;
    btn.idCommand = cmd_id;
    btn.fsState = TBSTATE_ENABLED;
    btn.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | BTNS_SHOWTEXT;
    btn.iString = reinterpret_cast<INT_PTR>(text.c_str());
    ::SendMessageW(hwnd_, TB_ADDBUTTONSW, 1, reinterpret_cast<LPARAM>(&btn));
}

void CToolBar::AddSeparator(int width) {
    TBBUTTON sep{};
    sep.iBitmap = width;
    sep.fsStyle = BTNS_SEP;
    ::SendMessageW(hwnd_, TB_ADDBUTTONSW, 1, reinterpret_cast<LPARAM>(&sep));
}

void CToolBar::AutoSize() const {
    ::SendMessageW(hwnd_, TB_AUTOSIZE, 0, 0);
}

bool CStatusBar::Create(HWND parent, HINSTANCE inst, int id) {
    HWND h = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr,
                             WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                             0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (!h) return false;
    hwnd_ = h;
    return true;
}

void CStatusBar::SetParts(const std::vector<int>& right_edges) {
    ::SendMessageW(hwnd_, SB_SETPARTS, right_edges.size(), reinterpret_cast<LPARAM>(right_edges.data()));
}

void CStatusBar::SetPaneText(int pane, const std::wstring& text) {
    ::SendMessageW(hwnd_, SB_SETTEXTW, static_cast<WPARAM>(pane), reinterpret_cast<LPARAM>(text.c_str()));
}

bool CTreeCtrl::Create(HWND parent, HINSTANCE inst, int id, DWORD style) {
    HWND h = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, nullptr, style,
                             0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (!h) return false;
    hwnd_ = h;
    return true;
}

void CTreeCtrl::SetImageList(HIMAGELIST himl) {
    TreeView_SetImageList(hwnd_, himl, TVSIL_NORMAL);
}

HTREEITEM CTreeCtrl::InsertItem(const std::wstring& text, int img, int sel_img, HTREEITEM parent, LPARAM param) {
    TVINSERTSTRUCTW tvis{};
    tvis.hParent = parent;
    tvis.hInsertAfter = TVI_LAST;
    tvis.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM;
    tvis.item.pszText = const_cast<LPWSTR>(text.c_str());
    tvis.item.iImage = img;
    tvis.item.iSelectedImage = sel_img;
    tvis.item.lParam = param;
    return TreeView_InsertItem(hwnd_, &tvis);
}

void CTreeCtrl::SetItemText(HTREEITEM item, const std::wstring& text) {
    TVITEMW tvi{};
    tvi.mask = TVIF_HANDLE | TVIF_TEXT;
    tvi.hItem = item;
    tvi.pszText = const_cast<LPWSTR>(text.c_str());
    TreeView_SetItem(hwnd_, &tvi);
}

void CTreeCtrl::Expand(HTREEITEM item) {
    TreeView_Expand(hwnd_, item, TVE_EXPAND);
}

void CTreeCtrl::SelectItem(HTREEITEM item) {
    TreeView_SelectItem(hwnd_, item);
}

HTREEITEM CTreeCtrl::GetSelectedItem() const {
    return TreeView_GetSelection(hwnd_);
}

LPARAM CTreeCtrl::GetItemData(HTREEITEM item) const {
    TVITEMW tvi{};
    tvi.mask = TVIF_HANDLE | TVIF_PARAM;
    tvi.hItem = item;
    if (TreeView_GetItem(hwnd_, &tvi)) return tvi.lParam;
    return 0;
}

bool CListCtrl::Create(HWND parent, HINSTANCE inst, int id) {
    HWND h = CreateWindowExW(
        WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (!h) return false;
    hwnd_ = h;
    ListView_SetExtendedListViewStyle(hwnd_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
    return true;
}

void CListCtrl::SetImageList(HIMAGELIST himl) {
    ListView_SetImageList(hwnd_, himl, LVSIL_SMALL);
}

void CListCtrl::InsertColumn(int col, const std::wstring& title, int width, int fmt) {
    LVCOLUMNW lvc{};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    lvc.fmt = fmt;
    lvc.cx = width;
    lvc.pszText = const_cast<LPWSTR>(title.c_str());
    lvc.iSubItem = col;
    ListView_InsertColumn(hwnd_, col, &lvc);
}

void CListCtrl::SetSortArrow(int active_col, int dir) {
    HWND hdr = ListView_GetHeader(hwnd_);
    if (!hdr) return;
    int count = Header_GetItemCount(hdr);
    for (int i = 0; i < count; ++i) {
        HDITEMW hdi{};
        hdi.mask = HDI_FORMAT;
        if (Header_GetItem(hdr, i, &hdi)) {
            hdi.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
            if (i == active_col) {
                hdi.fmt |= (dir > 0 ? HDF_SORTUP : HDF_SORTDOWN);
            }
            Header_SetItem(hdr, i, &hdi);
        }
    }
}

int CListCtrl::GetItemCount() const {
    return ListView_GetItemCount(hwnd_);
}

void CListCtrl::DeleteAllItems() {
    ListView_DeleteAllItems(hwnd_);
}

int CListCtrl::InsertItem(int row, const std::wstring& text, int img, LPARAM param) {
    LVITEMW lvi{};
    lvi.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
    lvi.iItem = row;
    lvi.iImage = img;
    lvi.pszText = const_cast<LPWSTR>(text.c_str());
    lvi.lParam = param;
    return ListView_InsertItem(hwnd_, &lvi);
}

void CListCtrl::SetItemText(int row, int col, const std::wstring& text) {
    ListView_SetItemText(hwnd_, row, col, const_cast<LPWSTR>(text.c_str()));
}

void CListCtrl::SetItemImage(int row, int img) {
    LVITEMW lvi{};
    lvi.mask = LVIF_IMAGE;
    lvi.iItem = row;
    lvi.iImage = img;
    ListView_SetItem(hwnd_, &lvi);
}

LPARAM CListCtrl::GetItemData(int row) const {
    LVITEMW lvi{};
    lvi.mask = LVIF_PARAM;
    lvi.iItem = row;
    if (ListView_GetItem(hwnd_, &lvi)) return lvi.lParam;
    return 0;
}

std::vector<int> CListCtrl::GetSelectedIndices() const {
    std::vector<int> out;
    if (!hwnd_ || !IsWindow(hwnd_)) return out;
    int pos = -1;
    while ((pos = ListView_GetNextItem(hwnd_, pos, LVNI_SELECTED)) >= 0) {
        out.push_back(pos);
    }
    return out;
}

void CListCtrl::SelectAll() {
    ListView_SetItemState(hwnd_, -1, LVIS_SELECTED, LVIS_SELECTED);
}

void CListCtrl::ClearSelection() {
    ListView_SetItemState(hwnd_, -1, 0, LVIS_SELECTED);
}

void CListCtrl::SelectRow(int row) {
    ListView_SetItemState(hwnd_, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
}

int CListCtrl::HitTestRow(POINT client_pt) const {
    LVHITTESTINFO ht{};
    ht.pt = client_pt;
    return ListView_HitTest(hwnd_, &ht);
}

bool CTabCtrl::Create(HWND parent, HINSTANCE inst, int id, int x, int y, int w, int h) {
    HWND ctrl = CreateWindowExW(0, WC_TABCONTROLW, nullptr,
                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS,
                                x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (!ctrl) return false;
    hwnd_ = ctrl;
    return true;
}

void CTabCtrl::AddTab(int index, const std::wstring& title) {
    TCITEMW tie{};
    tie.mask = TCIF_TEXT;
    tie.pszText = const_cast<LPWSTR>(title.c_str());
    TabCtrl_InsertItem(hwnd_, index, &tie);
}

int CTabCtrl::GetCurSel() const {
    return TabCtrl_GetCurSel(hwnd_);
}

void CTabCtrl::SetCurSel(int index) {
    TabCtrl_SetCurSel(hwnd_, index);
}

RECT CTabCtrl::GetDisplayRect() const {
    RECT rc{};
    GetWindowRect(hwnd_, &rc);
    HWND parent = GetParent(hwnd_);
    MapWindowPoints(nullptr, parent, reinterpret_cast<LPPOINT>(&rc), 2);
    TabCtrl_AdjustRect(hwnd_, FALSE, &rc);
    return rc;
}

// ── Crisp GDI Icon Generators ─────────────────────────────────────────────────

namespace {
HICON DrawIconBitmap(int sz, const std::function<void(HDC, int)>& painter) {
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sz;
    bmi.bmiHeader.biHeight = -sz;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP color_bmp = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP mask_bmp = CreateBitmap(sz, sz, 1, 1, nullptr);
    HGDIOBJ old = SelectObject(mem, color_bmp);

    // Clear transparent
    RECT full{0, 0, sz, sz};
    HBRUSH bg = CreateSolidBrush(RGB(255, 0, 255));
    FillRect(mem, &full, bg);
    DeleteObject(bg);

    painter(mem, sz);

    // Build mask from magenta chroma key
    HDC mask_dc = CreateCompatibleDC(screen);
    HGDIOBJ old_m = SelectObject(mask_dc, mask_bmp);
    auto* pixels = static_cast<uint32_t*>(bits);
    for (int y = 0; y < sz; ++y) {
        for (int x = 0; x < sz; ++x) {
            uint32_t px = pixels[y * sz + x] & 0x00FFFFFF;
            if (px == 0x00FF00FF) {
                pixels[y * sz + x] = 0x00000000;
                SetPixel(mask_dc, x, y, RGB(255, 255, 255));
            } else {
                pixels[y * sz + x] |= 0xFF000000;
                SetPixel(mask_dc, x, y, RGB(0, 0, 0));
            }
        }
    }
    SelectObject(mask_dc, old_m);
    DeleteDC(mask_dc);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);

    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = mask_bmp;
    ii.hbmColor = color_bmp;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(color_bmp);
    DeleteObject(mask_bmp);
    return icon;
}

void DrawBox(HDC hdc, int x, int y, int w, int h, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(hdc, br);
    HGDIOBJ op = SelectObject(hdc, pen);
    Rectangle(hdc, x, y, x + w, y + h);
    SelectObject(hdc, op);
    SelectObject(hdc, ob);
    DeleteObject(br);
    DeleteObject(pen);
}
} // namespace

HIMAGELIST CreateToolbarImageList(int sz) {
    HIMAGELIST himl = ImageList_Create(sz, sz, ILC_COLOR32 | ILC_MASK, 8, 2);
    auto add = [&](const std::function<void(HDC, int)>& fn) {
        HICON ic = DrawIconBitmap(sz, fn);
        ImageList_AddIcon(himl, ic);
        DestroyIcon(ic);
    };

    // 0: Add URL (blue globe + green plus)
    add([](HDC hdc, int s) {
        HBRUSH br = CreateSolidBrush(RGB(220, 236, 252));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(42, 111, 176));
        SelectObject(hdc, br); SelectObject(hdc, pen);
        Ellipse(hdc, 1, 1, s - 4, s - 4);
        DeleteObject(br); DeleteObject(pen);
        HPEN gp = CreatePen(PS_SOLID, 2, RGB(31, 138, 59));
        SelectObject(hdc, gp);
        MoveToEx(hdc, s - 5, s - 8, nullptr); LineTo(hdc, s - 5, s - 1);
        MoveToEx(hdc, s - 8, s - 5, nullptr); LineTo(hdc, s - 1, s - 5);
        DeleteObject(gp);
    });
    // 1: Start Queue (green play triangle)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 1, 2, s - 2, s - 4, RGB(234, 246, 234), RGB(47, 125, 50));
        POINT pts[3] = {{5, 4}, {s - 4, s / 2}, {5, s - 4}};
        HBRUSH br = CreateSolidBrush(RGB(47, 158, 68));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(47, 158, 68));
        SelectObject(hdc, br); SelectObject(hdc, pen);
        Polygon(hdc, pts, 3);
        DeleteObject(br); DeleteObject(pen);
    });
    // 2: Stop Queue (red stop square)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 1, 2, s - 2, s - 4, RGB(251, 234, 234), RGB(170, 51, 51));
        DrawBox(hdc, 5, 5, s - 10, s - 10, RGB(192, 57, 43), RGB(192, 57, 43));
    });
    // 3: Schedule (amber clock)
    add([](HDC hdc, int s) {
        HBRUSH br = CreateSolidBrush(RGB(255, 248, 230));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(138, 109, 59));
        SelectObject(hdc, br); SelectObject(hdc, pen);
        Ellipse(hdc, 2, 2, s - 2, s - 2);
        MoveToEx(hdc, s / 2, 4, nullptr); LineTo(hdc, s / 2, s / 2);
        LineTo(hdc, s - 4, s / 2 + 2);
        DeleteObject(br); DeleteObject(pen);
    });
    // 4: Open Folder (yellow folder)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 1, 3, 6, 3, RGB(255, 233, 168), RGB(154, 122, 30));
        DrawBox(hdc, 1, 5, s - 2, s - 7, RGB(246, 217, 122), RGB(154, 122, 30));
    });
    // 5: Extension (blue puzzle piece)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 3, 3, s - 6, s - 6, RGB(232, 241, 251), RGB(42, 111, 176));
        DrawBox(hdc, s / 2 - 2, 1, 4, 3, RGB(232, 241, 251), RGB(42, 111, 176));
    });
    // 6: Options (blue gear)
    add([](HDC hdc, int s) {
        HBRUSH br = CreateSolidBrush(RGB(220, 236, 252));
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(42, 111, 176));
        SelectObject(hdc, br); SelectObject(hdc, pen);
        Ellipse(hdc, 3, 3, s - 3, s - 3);
        DeleteObject(br); DeleteObject(pen);
    });
    return himl;
}

HIMAGELIST CreateCategoryImageList(int sz) {
    HIMAGELIST himl = ImageList_Create(sz, sz, ILC_COLOR32 | ILC_MASK, 12, 2);
    auto add = [&](const std::function<void(HDC, int)>& fn) {
        HICON ic = DrawIconBitmap(sz, fn);
        ImageList_AddIcon(himl, ic);
        DestroyIcon(ic);
    };

    // 0: All (folder)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 1, 3, 6, 3, RGB(255, 233, 168), RGB(154, 122, 30));
        DrawBox(hdc, 1, 5, s - 2, s - 7, RGB(246, 217, 122), RGB(154, 122, 30));
    });
    // 1: Unfinished (blue doc)
    add([](HDC hdc, int s) { DrawBox(hdc, 3, 2, s - 6, s - 4, RGB(232, 241, 251), RGB(42, 111, 176)); });
    // 2: Finished (green check doc)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 3, 2, s - 6, s - 4, RGB(234, 246, 234), RGB(47, 125, 50));
        HPEN gp = CreatePen(PS_SOLID, 2, RGB(47, 158, 68));
        SelectObject(hdc, gp);
        MoveToEx(hdc, 5, s / 2, nullptr); LineTo(hdc, s / 2 - 1, s - 5); LineTo(hdc, s - 4, 5);
        DeleteObject(gp);
    });
    // 3: Scheduled (clock)
    add([](HDC hdc, int s) {
        HBRUSH br = CreateSolidBrush(RGB(255, 248, 230));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(138, 109, 59));
        SelectObject(hdc, br); SelectObject(hdc, pen);
        Ellipse(hdc, 2, 2, s - 2, s - 2);
        MoveToEx(hdc, s / 2, 4, nullptr); LineTo(hdc, s / 2, s / 2); LineTo(hdc, s - 4, s / 2 + 2);
        DeleteObject(br); DeleteObject(pen);
    });
    // 4: Queues (blue bars)
    add([](HDC hdc, int s) {
        DrawBox(hdc, 2, 3, s - 4, 3, RGB(217, 230, 245), RGB(42, 111, 176));
        DrawBox(hdc, 2, 7, s - 4, 3, RGB(217, 230, 245), RGB(42, 111, 176));
        DrawBox(hdc, 2, 11, s - 4, 3, RGB(217, 230, 245), RGB(42, 111, 176));
    });
    // 5: Videos (purple)
    add([](HDC hdc, int s) { DrawBox(hdc, 2, 4, s - 4, s - 8, RGB(232, 226, 247), RGB(106, 76, 160)); });
    // 6: Music (amber)
    add([](HDC hdc, int s) { DrawBox(hdc, 3, 3, s - 6, s - 6, RGB(250, 232, 210), RGB(181, 101, 29)); });
    // 7: Documents (blue)
    add([](HDC hdc, int s) { DrawBox(hdc, 3, 2, s - 6, s - 4, RGB(255, 255, 255), RGB(42, 111, 176)); });
    // 8: Programs (green window)
    add([](HDC hdc, int s) { DrawBox(hdc, 2, 3, s - 4, s - 6, RGB(234, 246, 234), RGB(47, 125, 50)); });
    // 9: Compressed (archive brown)
    add([](HDC hdc, int s) { DrawBox(hdc, 3, 2, s - 6, s - 4, RGB(243, 226, 199), RGB(138, 109, 59)); });
    // 10: Images (green landscape)
    add([](HDC hdc, int s) { DrawBox(hdc, 2, 3, s - 4, s - 6, RGB(238, 247, 234), RGB(47, 125, 50)); });
    // 11: Other (gray doc)
    add([](HDC hdc, int s) { DrawBox(hdc, 3, 2, s - 6, s - 4, RGB(245, 245, 245), RGB(119, 119, 119)); });
    return himl;
}

std::wstring BrowseForFolderDialog(HWND owner, const std::wstring& title, const std::wstring& initial) {
    std::wstring result;
    IFileOpenDialog* pDlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDlg))) && pDlg) {
        DWORD opts = 0;
        pDlg->GetOptions(&opts);
        pDlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        pDlg->SetTitle(title.c_str());
        if (!initial.empty()) {
            IShellItem* psi = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), nullptr, IID_PPV_ARGS(&psi))) && psi) {
                pDlg->SetFolder(psi);
                psi->Release();
            }
        }
        if (SUCCEEDED(pDlg->Show(owner))) {
            IShellItem* psi = nullptr;
            if (SUCCEEDED(pDlg->GetResult(&psi)) && psi) {
                PWSTR path = nullptr;
                if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                    result = path;
                    CoTaskMemFree(path);
                }
                psi->Release();
            }
        }
        pDlg->Release();
    }
    return result;
}

std::wstring BrowseForSaveFileDialog(HWND owner, const std::wstring& title, const std::wstring& default_path,
                                     const wchar_t* filter) {
    wchar_t buf[MAX_PATH * 2]{};
    wcsncpy_s(buf, default_path.c_str(), _TRUNCATE);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = title.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) return buf;
    return {};
}

std::wstring BrowseForOpenFileDialog(HWND owner, const std::wstring& title, const wchar_t* filter) {
    wchar_t buf[MAX_PATH * 2]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = title.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) return buf;
    return {};
}

} // namespace sdl::ui
