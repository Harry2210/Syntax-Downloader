#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>
#include <vector>

namespace sdl::ui {

struct UiTheme {
    std::string id;
    std::wstring display_name;
    bool is_dark = false;

    COLORREF frame_bg = RGB(240, 240, 240);
    COLORREF panel_bg = RGB(240, 240, 240);
    COLORREF list_bg = RGB(255, 255, 255);
    COLORREF list_alt_bg = RGB(248, 250, 253);
    COLORREF list_sel_bg = RGB(0, 120, 215);
    COLORREF list_sel_fg = RGB(255, 255, 255);
    COLORREF text = RGB(25, 28, 34);
    COLORREF muted_text = RGB(102, 108, 118);

    COLORREF accent = RGB(10, 92, 168);
    COLORREF graph_bg = RGB(255, 255, 255);
    COLORREF graph_title = RGB(10, 36, 106);
    COLORREF graph_grid = RGB(228, 232, 238);

    COLORREF progress_track = RGB(224, 228, 234);
    COLORREF progress_dl = RGB(42, 111, 176);
    COLORREF progress_ok = RGB(47, 158, 68);
    COLORREF progress_pause = RGB(217, 155, 38);
    COLORREF progress_err = RGB(192, 57, 43);
    COLORREF progress_stop = RGB(130, 130, 130);
};

const UiTheme& get_theme(const std::string& id);
const std::vector<UiTheme>& all_themes();
void apply_window_dark_titlebar(HWND hwnd, bool dark);

} // namespace sdl::ui
