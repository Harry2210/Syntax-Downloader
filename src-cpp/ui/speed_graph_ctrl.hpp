#pragma once

#include "ui/mfc_win32.hpp"
#include "ui/theme.hpp"
#include <deque>
#include <cstdint>

namespace sdl::ui {

class CSpeedGraphCtrl : public CWnd {
public:
    bool Create(HWND parent, HINSTANCE inst, int id);
    void PushSample(uint64_t bytes_per_sec);
    void SetTheme(const UiTheme& theme);
    uint64_t LatestSpeed() const { return samples_.empty() ? 0 : samples_.back(); }

protected:
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    std::deque<uint64_t> samples_;
    UiTheme theme_ = get_theme("light");
    static constexpr size_t kMaxPoints = 60;

    void OnPaint();
};

} // namespace sdl::ui
