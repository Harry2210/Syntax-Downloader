#define NOMINMAX
#include "ui/theme.hpp"
#include "core/utf8.hpp"

#include <algorithm>

namespace sdl::ui {

const std::vector<UiTheme>& all_themes() {
    static const std::vector<UiTheme> kThemes = {
        {
            "light",
            L"Classic Light (Default)",
            false,
            RGB(240, 240, 240),
            RGB(240, 240, 240),
            RGB(255, 255, 255),
            RGB(248, 250, 253),
            RGB(0, 120, 215),
            RGB(255, 255, 255),
            RGB(24, 28, 34),
            RGB(102, 108, 118),
            RGB(10, 92, 168),
            RGB(255, 255, 255),
            RGB(10, 36, 106),
            RGB(228, 232, 238),
            RGB(224, 228, 234),
            RGB(42, 111, 176),
            RGB(47, 158, 68),
            RGB(217, 155, 38),
            RGB(192, 57, 43),
            RGB(130, 130, 130),
        },
        {
            "dark",
            L"Dark Mode",
            true,
            RGB(28, 31, 38),
            RGB(34, 38, 46),
            RGB(24, 26, 32),
            RGB(30, 33, 41),
            RGB(38, 79, 120),
            RGB(255, 255, 255),
            RGB(230, 237, 243),
            RGB(145, 156, 171),
            RGB(56, 189, 248),
            RGB(24, 26, 32),
            RGB(125, 211, 252),
            RGB(46, 52, 64),
            RGB(50, 56, 68),
            RGB(56, 189, 248),
            RGB(52, 211, 153),
            RGB(251, 191, 36),
            RGB(248, 113, 113),
            RGB(115, 125, 140),
        },
        {
            "ocean",
            L"IDM Midnight Ocean",
            true,
            RGB(15, 23, 42),
            RGB(22, 33, 56),
            RGB(18, 28, 48),
            RGB(23, 35, 60),
            RGB(29, 78, 137),
            RGB(248, 250, 252),
            RGB(226, 232, 240),
            RGB(148, 163, 184),
            RGB(34, 211, 238),
            RGB(18, 28, 48),
            RGB(103, 232, 249),
            RGB(36, 52, 82),
            RGB(40, 55, 86),
            RGB(34, 211, 238),
            RGB(52, 211, 153),
            RGB(250, 204, 21),
            RGB(248, 113, 113),
            RGB(100, 116, 139),
        },
        {
            "emerald",
            L"Emerald Slate",
            true,
            RGB(20, 29, 26),
            RGB(26, 37, 33),
            RGB(18, 25, 22),
            RGB(23, 33, 29),
            RGB(22, 101, 74),
            RGB(245, 255, 250),
            RGB(226, 242, 235),
            RGB(134, 166, 152),
            RGB(16, 185, 129),
            RGB(18, 25, 22),
            RGB(110, 231, 183),
            RGB(40, 56, 49),
            RGB(42, 60, 52),
            RGB(16, 185, 129),
            RGB(52, 211, 153),
            RGB(251, 191, 36),
            RGB(248, 113, 113),
            RGB(107, 128, 119),
        }
    };
    return kThemes;
}

const UiTheme& get_theme(const std::string& id) {
    std::string key = to_lower_ascii(trim_ascii(id));
    const auto& list = all_themes();
    for (const auto& t : list) {
        if (t.id == key) return t;
    }
    return list[0];
}

void apply_window_dark_titlebar(HWND hwnd, bool dark) {
    if (!hwnd) return;
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto set_attr = reinterpret_cast<Fn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
    if (set_attr) {
        BOOL val = dark ? TRUE : FALSE;
        // DWMWA_USE_IMMERSIVE_DARK_MODE (20 on Win11/20H1+, 19 on older Win10)
        if (FAILED(set_attr(hwnd, 20, &val, sizeof(val)))) {
            set_attr(hwnd, 19, &val, sizeof(val));
        }
    }
    FreeLibrary(dwm);
}

} // namespace sdl::ui
