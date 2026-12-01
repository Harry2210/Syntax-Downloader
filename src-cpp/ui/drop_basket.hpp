#pragma once

#include "ui/mfc_win32.hpp"
#include "ui/theme.hpp"

#include <functional>
#include <string>
#include <vector>

namespace sdl::ui {

class CDropBasketWnd : public CWnd {
public:
    using DropUrlsFn = std::function<void(std::vector<std::string>)>;
    using RestoreFn = std::function<void()>;

    ~CDropBasketWnd() override;
    bool CreateBasket(HWND owner, HINSTANCE inst, const UiTheme& theme,
                      DropUrlsFn on_drop_urls, RestoreFn on_restore);
    void UpdateStats(uint64_t speed_bps, size_t active_count);
    void SetTheme(const UiTheme& theme);
    void SetVisible(bool show);

protected:
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    UiTheme theme_ = get_theme("light");
    uint64_t speed_bps_ = 0;
    size_t active_count_ = 0;
    struct IDropTarget* drop_target_ = nullptr;
    DropUrlsFn on_drop_urls_;
    RestoreFn on_restore_;

    void OnPaint();
};

} // namespace sdl::ui
