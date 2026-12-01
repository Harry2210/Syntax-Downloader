#pragma once

#include "engine/download_engine.hpp"
#include "ui/mfc_win32.hpp"
#include "ui/theme.hpp"

#include <string>

namespace sdl::ui {

class CDownloadProgressDlg : public CWnd {
public:
    CDownloadProgressDlg(engine::DownloadEngine& engine, std::string download_id, const UiTheme& theme);
    ~CDownloadProgressDlg() override;

    bool CreateModeless(HWND parent, HINSTANCE inst);
    void UpdateSnapshot(const engine::Download& dl);
    void SetTheme(const UiTheme& theme);
    const std::string& download_id() const { return id_; }

protected:
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    engine::DownloadEngine& engine_;
    std::string id_;
    engine::Download dl_;
    UiTheme theme_;
    HFONT font_ = nullptr;
    HFONT bold_font_ = nullptr;
    HBRUSH bg_brush_ = nullptr;

    HWND lbl_file_ = nullptr;
    HWND lbl_url_ = nullptr;
    HWND lbl_status_ = nullptr;
    HWND lbl_size_ = nullptr;
    HWND lbl_speed_ = nullptr;
    HWND lbl_eta_ = nullptr;
    HWND pb_total_ = nullptr;
    HWND seg_strip_ = nullptr;
    HWND btn_pause_ = nullptr;
    HWND btn_cancel_ = nullptr;
    HWND btn_folder_ = nullptr;
    HWND btn_close_ = nullptr;

    void RefreshControls();
    void PaintSegmentStrip(HDC hdc, RECT rc);
    static LRESULT CALLBACK StripProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR uid, DWORD_PTR data);
};

} // namespace sdl::ui
