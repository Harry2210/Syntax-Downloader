#define NOMINMAX
#include "ui/drop_basket.hpp"
#include "core/utf8.hpp"
#include "engine/url_tools.hpp"
#include "win32/win32_file.hpp"

#include <gdiplus.h>
#include <ole2.h>
#include <shellapi.h>

#include <atomic>

namespace sdl::ui {

namespace {
constexpr const wchar_t* kBasketClass = L"SyntaxDownloaderDropBasket";

class CBasketDropTarget final : public IDropTarget {
public:
    explicit CBasketDropTarget(CDropBasketWnd::DropUrlsFn on_urls) : on_urls_(std::move(on_urls)) {}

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
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* obj, DWORD, POINTL, DWORD* eff) override {
        ok_ = obj && (obj->QueryGetData(&fmt_u_) == S_OK || obj->QueryGetData(&fmt_h_) == S_OK);
        if (eff) *eff = ok_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* eff) override {
        if (eff) *eff = ok_ ? DROPEFFECT_COPY : DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override { ok_ = false; return S_OK; }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* obj, DWORD, POINTL, DWORD* eff) override {
        ok_ = false;
        if (!obj) return E_INVALIDARG;
        STGMEDIUM stg{};
        if (SUCCEEDED(obj->GetData(&fmt_u_, &stg))) {
            if (void* p = GlobalLock(stg.hGlobal)) {
                auto urls = engine::parse_batch_urls(wide_to_utf8(static_cast<const wchar_t*>(p)), 100);
                GlobalUnlock(stg.hGlobal);
                if (!urls.empty() && on_urls_) on_urls_(std::move(urls));
            }
            ReleaseStgMedium(&stg);
            if (eff) *eff = DROPEFFECT_COPY;
            return S_OK;
        }
        if (SUCCEEDED(obj->GetData(&fmt_h_, &stg))) {
            HDROP hd = reinterpret_cast<HDROP>(stg.hGlobal);
            UINT n = DragQueryFileW(hd, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::string> collected;
            for (UINT i = 0; i < n; ++i) {
                wchar_t path[MAX_PATH]{};
                if (DragQueryFileW(hd, i, path, MAX_PATH) == 0) continue;
                std::string raw;
                if (!win32::read_all_bytes(path, raw)) continue;
                auto parsed = engine::parse_batch_urls(raw, 100);
                collected.insert(collected.end(), parsed.begin(), parsed.end());
            }
            if (!collected.empty() && on_urls_) on_urls_(std::move(collected));
            ReleaseStgMedium(&stg);
            if (eff) *eff = DROPEFFECT_COPY;
            return S_OK;
        }
        if (eff) *eff = DROPEFFECT_NONE;
        return S_OK;
    }

private:
    std::atomic<ULONG> refs_{1};
    bool ok_ = false;
    FORMATETC fmt_u_{CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    FORMATETC fmt_h_{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    CDropBasketWnd::DropUrlsFn on_urls_;
};
} // namespace

CDropBasketWnd::~CDropBasketWnd() {
    if (hwnd_ && drop_target_) {
        RevokeDragDrop(hwnd_);
        drop_target_->Release();
        drop_target_ = nullptr;
    }
    if (hwnd_ && IsWindow(hwnd_)) DestroyWindow(hwnd_);
}

bool CDropBasketWnd::CreateBasket(HWND owner, HINSTANCE inst, const UiTheme& theme,
                                  DropUrlsFn on_drop_urls, RestoreFn on_restore) {
    theme_ = theme;
    on_drop_urls_ = std::move(on_drop_urls);
    on_restore_ = std::move(on_restore);

    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
        wc.lpfnWndProc = &CWnd::StaticWndProc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_SIZEALL);
        wc.lpszClassName = kBasketClass;
        RegisterClassExW(&wc);
        registered = true;
    }

    int w = ScaleDpi(176, owner);
    int h = ScaleDpi(52, owner);
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.right - w - ScaleDpi(24, owner);
    int y = wa.bottom - h - ScaleDpi(24, owner);

    if (!CreateEx(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, kBasketClass, L"Syntax Drop Basket",
                  WS_POPUP | WS_BORDER, x, y, w, h, owner, nullptr, inst)) {
        return false;
    }

    auto* dt = new CBasketDropTarget(on_drop_urls_);
    if (SUCCEEDED(RegisterDragDrop(hwnd_, dt))) {
        drop_target_ = dt;
    } else {
        dt->Release();
    }
    return true;
}

void CDropBasketWnd::UpdateStats(uint64_t speed_bps, size_t active_count) {
    if (speed_bps_ == speed_bps && active_count_ == active_count) return;
    speed_bps_ = speed_bps;
    active_count_ = active_count;
    if (is_valid() && IsWindowVisible(hwnd_)) Invalidate(false);
}

void CDropBasketWnd::SetTheme(const UiTheme& theme) {
    theme_ = theme;
    if (is_valid()) Invalidate(false);
}

void CDropBasketWnd::SetVisible(bool show) {
    if (!is_valid()) return;
    ShowWindow(show ? SW_SHOWNA : SW_HIDE);
}

LRESULT CDropBasketWnd::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        case WM_NCHITTEST:
            return HTCAPTION;
        case WM_NCLBUTTONDBLCLK:
            if (on_restore_) on_restore_();
            return 0;
        case WM_DESTROY:
            if (drop_target_) {
                RevokeDragDrop(hwnd_);
                drop_target_->Release();
                drop_target_ = nullptr;
            }
            break;
        default:
            break;
    }
    return DefProc(msg, wp, lp);
}

void CDropBasketWnd::OnPaint() {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w > 0 && h > 0) {
        Gdiplus::Graphics g(hdc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        Gdiplus::SolidBrush bg(Gdiplus::Color(255, GetRValue(theme_.panel_bg), GetGValue(theme_.panel_bg), GetBValue(theme_.panel_bg)));
        g.FillRectangle(&bg, 0, 0, w, h);

        Gdiplus::SolidBrush bar(Gdiplus::Color(255, GetRValue(theme_.accent), GetGValue(theme_.accent), GetBValue(theme_.accent)));
        g.FillRectangle(&bar, 0, 0, 6, h);

        Gdiplus::Font f_bold(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
        Gdiplus::Font f_sub(L"Segoe UI", 8.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
        Gdiplus::SolidBrush fg(Gdiplus::Color(255, GetRValue(theme_.text), GetGValue(theme_.text), GetBValue(theme_.text)));
        Gdiplus::SolidBrush sub(Gdiplus::Color(255, GetRValue(theme_.muted_text), GetGValue(theme_.muted_text), GetBValue(theme_.muted_text)));

        std::wstring top = utf8_to_wide(format_speed(speed_bps_));
        std::wstring bot = active_count_ > 0
            ? (std::to_wstring(active_count_) + L" active  |  Drop URL")
            : L"Drop link to download";
        g.DrawString(top.c_str(), -1, &f_bold, Gdiplus::PointF(14.0f, 6.0f), &fg);
        g.DrawString(bot.c_str(), -1, &f_sub, Gdiplus::PointF(14.0f, 26.0f), &sub);
    }
    EndPaint(hwnd_, &ps);
}

} // namespace sdl::ui
