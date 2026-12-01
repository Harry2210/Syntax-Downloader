#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sdl::ui {

// Resource IDs shared with resource.rc
constexpr int IDI_APP_ICON = 101;

// MFC-style base window wrapper around a Win32 HWND
class CWnd {
public:
    CWnd() = default;
    virtual ~CWnd();

    CWnd(const CWnd&) = delete;
    CWnd& operator=(const CWnd&) = delete;

    HWND hwnd() const { return hwnd_; }
    bool is_valid() const { return hwnd_ != nullptr && IsWindow(hwnd_); }

    bool CreateEx(DWORD ex_style, const wchar_t* class_name, const wchar_t* title,
                  DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu_or_id, HINSTANCE inst);
    bool SubclassControl(HWND ctrl_hwnd);

    void Attach(HWND h) { hwnd_ = h; }
    HWND Detach() { HWND h = hwnd_; hwnd_ = nullptr; return h; }

    void ShowWindow(int cmd) const;
    void MoveWindow(int x, int y, int w, int h, bool repaint = true) const;
    void SetFont(HFONT font, bool redraw = true) const;
    void SetWindowTextW(const std::wstring& text) const;
    std::wstring GetWindowTextW() const;
    void EnableWindow(bool enable) const;
    void Invalidate(bool erase = false) const;
    UINT_PTR SetTimer(UINT_PTR id, UINT elapse_ms) const;
    void KillTimer(UINT_PTR id) const;
    LRESULT SendMessage(UINT msg, WPARAM wp = 0, LPARAM lp = 0) const;
    BOOL PostMessage(UINT msg, WPARAM wp = 0, LPARAM lp = 0) const;

    static int ScaleDpi(int px, HWND hwnd = nullptr);
    static HFONT CreateUiFont(int pt_size = 9, bool bold = false);

protected:
    HWND hwnd_ = nullptr;
    bool subclassed_ = false;

    virtual LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp);
    virtual LRESULT DefProc(UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

private:
    static LRESULT CALLBACK StaticSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                               UINT_PTR subclass_id, DWORD_PTR ref_data);
};

// MFC-style top-level frame window
class CFrameWnd : public CWnd {
public:
    bool CreateFrame(HINSTANCE inst, const wchar_t* class_name, const std::wstring& title,
                     int w, int h, HMENU menu = nullptr);
    void SetAccelTable(HACCEL accel) { accel_ = accel; }
    int RunMessageLoop();

protected:
    HACCEL accel_ = nullptr;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;
    virtual void OnCreate() {}
    virtual void OnSize(int width, int height) {}
    virtual bool OnCommand(WORD id, WORD code, HWND src) { return false; }
    virtual LRESULT OnNotify(NMHDR* nm) { return 0; }
    virtual bool OnCloseRequested() { return true; }
};

// MFC-style modal Win32 dialog constructed dynamically or with controls
class CDialog : public CWnd {
public:
    INT_PTR DoModal(HWND parent, HINSTANCE inst, const std::wstring& title, int width_px, int height_px);

protected:
    HFONT font_ = nullptr;
    HFONT bold_font_ = nullptr;
    int result_ = IDCANCEL;
    bool closed_ = false;

    void EndDialog(int result);
    virtual void OnInitDialog() {}
    virtual bool OnCommand(WORD id, WORD code, HWND src) { return false; }
    virtual LRESULT OnNotify(NMHDR* nm) { return 0; }
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

    HWND CreateLabel(const std::wstring& text, int x, int y, int w, int h, int id = -1, DWORD extra = 0);
    HWND CreateEdit(const std::wstring& text, int x, int y, int w, int h, int id, DWORD extra = 0);
    HWND CreateButton(const std::wstring& text, int x, int y, int w, int h, int id, bool is_default = false);
    HWND CreateCheckBox(const std::wstring& text, int x, int y, int w, int h, int id, bool checked = false);
    HWND CreateGroupBox(const std::wstring& text, int x, int y, int w, int h, int id = -1);
};

// Thin MFC-style Win32 Common Control wrappers
class CToolBar : public CWnd {
public:
    bool Create(HWND parent, HINSTANCE inst, int id);
    void SetImageList(HIMAGELIST himl);
    void AddButton(int cmd_id, int img_index, const std::wstring& text, const std::wstring& tooltip);
    void AddSeparator(int width = 8);
    void AutoSize() const;
};

class CStatusBar : public CWnd {
public:
    bool Create(HWND parent, HINSTANCE inst, int id);
    void SetParts(const std::vector<int>& right_edges);
    void SetPaneText(int pane, const std::wstring& text);
};

class CTreeCtrl : public CWnd {
public:
    bool Create(HWND parent, HINSTANCE inst, int id, DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER |
                TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS);
    void SetImageList(HIMAGELIST himl);
    HTREEITEM InsertItem(const std::wstring& text, int img, int sel_img, HTREEITEM parent, LPARAM param);
    void SetItemText(HTREEITEM item, const std::wstring& text);
    void Expand(HTREEITEM item);
    void SelectItem(HTREEITEM item);
    HTREEITEM GetSelectedItem() const;
    LPARAM GetItemData(HTREEITEM item) const;
};

class CListCtrl : public CWnd {
public:
    bool Create(HWND parent, HINSTANCE inst, int id);
    void SetImageList(HIMAGELIST himl);
    void InsertColumn(int col, const std::wstring& title, int width, int fmt = LVCFMT_LEFT);
    void SetSortArrow(int col, int dir); // dir: 1=asc, -1=desc, 0=none
    int GetItemCount() const;
    void DeleteAllItems();
    int InsertItem(int row, const std::wstring& text, int img, LPARAM param);
    void SetItemText(int row, int col, const std::wstring& text);
    void SetItemImage(int row, int img);
    LPARAM GetItemData(int row) const;
    std::vector<int> GetSelectedIndices() const;
    void SelectAll();
    void ClearSelection();
    void SelectRow(int row);
    int HitTestRow(POINT client_pt) const;
};

class CTabCtrl : public CWnd {
public:
    bool Create(HWND parent, HINSTANCE inst, int id, int x, int y, int w, int h);
    void AddTab(int index, const std::wstring& title);
    int GetCurSel() const;
    void SetCurSel(int index);
    RECT GetDisplayRect() const;
};

// Helpers for crisp GDI-drawn icons and standard Win32 file/folder pickers
HIMAGELIST CreateToolbarImageList(int size_px);
HIMAGELIST CreateCategoryImageList(int size_px);

std::wstring BrowseForFolderDialog(HWND owner, const std::wstring& title, const std::wstring& initial = L"");
std::wstring BrowseForSaveFileDialog(HWND owner, const std::wstring& title, const std::wstring& default_path,
                                     const wchar_t* filter = L"All Files (*.*)\0*.*\0");
std::wstring BrowseForOpenFileDialog(HWND owner, const std::wstring& title,
                                     const wchar_t* filter = L"JSON Files (*.json)\0*.json\0All Files (*.*)\0*.*\0");

} // namespace sdl::ui
