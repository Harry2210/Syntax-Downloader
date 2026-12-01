#define NOMINMAX
#include "ui/speed_graph_ctrl.hpp"
#include "core/utf8.hpp"

#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sdl::ui {

namespace {
Gdiplus::Color ToGdip(COLORREF c, BYTE alpha = 255) {
    return Gdiplus::Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

double ChooseBinaryCeiling(uint64_t raw_max) {
    // Clean binary speed ceilings so 4 grid subdivisions stay crisp (256 KB/s, 512 KB/s, 1 MB/s, ...)
    constexpr double kSteps[] = {
        256.0 * 1024.0,
        512.0 * 1024.0,
        1024.0 * 1024.0,
        2.0 * 1024.0 * 1024.0,
        4.0 * 1024.0 * 1024.0,
        8.0 * 1024.0 * 1024.0,
        16.0 * 1024.0 * 1024.0,
        32.0 * 1024.0 * 1024.0,
        64.0 * 1024.0 * 1024.0,
        128.0 * 1024.0 * 1024.0,
        256.0 * 1024.0 * 1024.0,
        512.0 * 1024.0 * 1024.0,
        1024.0 * 1024.0 * 1024.0
    };
    double target = static_cast<double>(raw_max) * 1.15;
    for (double s : kSteps) {
        if (target <= s) return s;
    }
    return target;
}
} // namespace

bool CSpeedGraphCtrl::Create(HWND parent, HINSTANCE inst, int id) {
    static const wchar_t* kClass = L"SyntaxDownloaderSpeedGraph";
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = kClass;
        RegisterClassExW(&wc);
        registered = true;
    }

    HWND h = CreateWindowExW(
        WS_EX_CLIENTEDGE, kClass, nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
    if (!h) return false;
    SubclassControl(h);
    samples_.assign(kMaxPoints, 0);
    return true;
}

void CSpeedGraphCtrl::SetTheme(const UiTheme& theme) {
    theme_ = theme;
    if (is_valid()) Invalidate(false);
}

void CSpeedGraphCtrl::PushSample(uint64_t bytes_per_sec) {
    samples_.push_back(bytes_per_sec);
    while (samples_.size() > kMaxPoints) {
        samples_.pop_front();
    }
    Invalidate(false);
}

LRESULT CSpeedGraphCtrl::WndProc(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            OnPaint();
            return 0;
        default:
            return DefProc(msg, wp, lp);
    }
}

void CSpeedGraphCtrl::OnPaint() {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd_, &ps);
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) {
        EndPaint(hwnd_, &ps);
        return;
    }

    HDC mem_dc = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old_bmp = SelectObject(mem_dc, bmp);

    {
        Gdiplus::Graphics g(mem_dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        Gdiplus::SolidBrush bg_brush(ToGdip(theme_.graph_bg));
        g.FillRectangle(&bg_brush, 0, 0, w, h);

        const float pad_l = static_cast<float>(ScaleDpi(68, hwnd_));
        const float pad_r = static_cast<float>(ScaleDpi(12, hwnd_));
        const float pad_t = static_cast<float>(ScaleDpi(20, hwnd_));
        const float pad_b = static_cast<float>(ScaleDpi(18, hwnd_));
        const float plot_w = std::max(10.0f, static_cast<float>(w) - pad_l - pad_r);
        const float plot_h = std::max(10.0f, static_cast<float>(h) - pad_t - pad_b);

        uint64_t raw_max = 0;
        for (uint64_t s : samples_) raw_max = std::max(raw_max, s);
        double max_speed = ChooseBinaryCeiling(raw_max);

        Gdiplus::Font label_font(L"Segoe UI", 8.0f, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint);
        Gdiplus::Font title_font(L"Segoe UI", 9.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPoint);
        Gdiplus::SolidBrush label_brush(ToGdip(theme_.muted_text));
        Gdiplus::SolidBrush title_brush(ToGdip(theme_.graph_title));
        Gdiplus::Pen grid_pen(ToGdip(theme_.graph_grid), 1.0f);

        Gdiplus::StringFormat fmt_right;
        fmt_right.SetAlignment(Gdiplus::StringAlignmentFar);
        fmt_right.SetLineAlignment(Gdiplus::StringAlignmentCenter);

        for (int i = 0; i <= 4; ++i) {
            float y = pad_t + (plot_h / 4.0f) * static_cast<float>(i);
            g.DrawLine(&grid_pen, pad_l, y, pad_l + plot_w, y);

            uint64_t val = static_cast<uint64_t>(max_speed - (max_speed / 4.0) * static_cast<double>(i));
            std::wstring lbl = utf8_to_wide(format_speed(val));
            Gdiplus::RectF tr(2.0f, y - 8.0f, pad_l - 8.0f, 16.0f);
            g.DrawString(lbl.c_str(), -1, &label_font, tr, &fmt_right, &label_brush);
        }

        Gdiplus::StringFormat fmt_center;
        fmt_center.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"60s", -1, &label_font, Gdiplus::PointF(pad_l, pad_t + plot_h + 2.0f), &fmt_center, &label_brush);
        g.DrawString(L"30s", -1, &label_font, Gdiplus::PointF(pad_l + plot_w * 0.5f, pad_t + plot_h + 2.0f), &fmt_center, &label_brush);
        g.DrawString(L"now", -1, &label_font, Gdiplus::PointF(pad_l + plot_w - 6.0f, pad_t + plot_h + 2.0f), &fmt_center, &label_brush);

        if (samples_.size() >= 2) {
            std::vector<Gdiplus::PointF> pts;
            pts.reserve(samples_.size());
            size_t offset = kMaxPoints > samples_.size() ? (kMaxPoints - samples_.size()) : 0;
            for (size_t i = 0; i < samples_.size(); ++i) {
                float x = pad_l + (static_cast<float>(offset + i) / static_cast<float>(kMaxPoints - 1)) * plot_w;
                float ratio = static_cast<float>(static_cast<double>(samples_[i]) / max_speed);
                ratio = std::clamp(ratio, 0.0f, 1.0f);
                float y = pad_t + plot_h - ratio * plot_h;
                pts.emplace_back(x, y);
            }

            Gdiplus::GraphicsPath fill_path;
            fill_path.AddLines(pts.data(), static_cast<INT>(pts.size()));
            fill_path.AddLine(pts.back().X, pad_t + plot_h, pts.front().X, pad_t + plot_h);
            fill_path.CloseFigure();

            Gdiplus::LinearGradientBrush grad(
                Gdiplus::PointF(0.0f, pad_t),
                Gdiplus::PointF(0.0f, pad_t + plot_h),
                ToGdip(theme_.accent, 84),
                ToGdip(theme_.accent, 8));
            g.FillPath(&grad, &fill_path);

            Gdiplus::Pen line_pen(ToGdip(theme_.accent, 255), 2.0f);
            g.DrawLines(&line_pen, pts.data(), static_cast<INT>(pts.size()));

            const auto& last = pts.back();
            Gdiplus::SolidBrush dot_brush(ToGdip(theme_.accent, 255));
            Gdiplus::Pen dot_ring(ToGdip(theme_.graph_bg, 255), 1.5f);
            g.FillEllipse(&dot_brush, last.X - 3.5f, last.Y - 3.5f, 7.0f, 7.0f);
            g.DrawEllipse(&dot_ring, last.X - 3.5f, last.Y - 3.5f, 7.0f, 7.0f);
        }

        std::wstring spd_text = utf8_to_wide(format_speed(LatestSpeed()));
        g.DrawString(spd_text.c_str(), -1, &title_font, Gdiplus::PointF(pad_l + 4.0f, 3.0f), &title_brush);
    }

    BitBlt(hdc, 0, 0, w, h, mem_dc, 0, 0, SRCCOPY);
    SelectObject(mem_dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(mem_dc);
    EndPaint(hwnd_, &ps);
}

} // namespace sdl::ui
