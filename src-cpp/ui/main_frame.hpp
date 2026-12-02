#pragma once

#include "engine/download_engine.hpp"
#include "ui/drop_basket.hpp"
#include "ui/mfc_win32.hpp"
#include "ui/progress_dialog.hpp"
#include "ui/speed_graph_ctrl.hpp"
#include "ui/theme.hpp"
#include "win32/win32_clipboard.hpp"
#include "win32/win32_tray.hpp"

#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <vector>

namespace sdl::ui {

class CMainFrame : public CFrameWnd {
public:
    explicit CMainFrame(engine::DownloadEngine& engine);
    ~CMainFrame() override;

    bool CreateMainWindow(HINSTANCE inst, bool start_minimized);

protected:
    void OnCreate() override;
    void OnSize(int width, int height) override;
    bool OnCommand(WORD id, WORD code, HWND src) override;
    LRESULT OnNotify(NMHDR* nm) override;
    bool OnCloseRequested() override;
    LRESULT WndProc(UINT msg, WPARAM wp, LPARAM lp) override;

private:
    enum class ViewFilter {
        All, Unfinished, Completed, Scheduled, MainQueue,
        CatVideos, CatMusic, CatDocuments, CatPrograms, CatCompressed, CatImages, CatOther
    };
    enum class SortColumn {
        Filename = 0, Status = 1, Size = 2, Speed = 3, Progress = 4, Description = 5, DateAdded = 6
    };

    engine::DownloadEngine& engine_;
    win32::TrayIcon tray_;
    win32::ClipboardMonitor clipboard_;

    HFONT ui_font_ = nullptr;
    HFONT bold_font_ = nullptr;
    HMENU menubar_ = nullptr;
    HMENU speed_menu_ = nullptr;
    HMENU theme_menu_ = nullptr;
    UiTheme theme_ = get_theme("light");
    HBRUSH frame_brush_ = nullptr;
    HBRUSH panel_brush_ = nullptr;
    HBRUSH list_brush_ = nullptr;
    struct IDropTarget* drop_target_ = nullptr;
    HIMAGELIST tb_iml_ = nullptr;
    HIMAGELIST cat_iml_ = nullptr;

    CToolBar toolbar_;
    HWND search_edit_ = nullptr;
    CTreeCtrl tree_;
    CListCtrl list_;
    CSpeedGraphCtrl speed_graph_;
    CStatusBar statusbar_;

    // Queue stats labels
    HWND stats_box_ = nullptr;
    HWND lbl_stats_title_ = nullptr;
    HWND lbl_active_ = nullptr;
    HWND lbl_waiting_ = nullptr;
    HWND lbl_completed_ = nullptr;
    HWND lbl_total_ = nullptr;

    // Tree node handles
    HTREEITEM ti_all_ = nullptr;
    HTREEITEM ti_unfinished_ = nullptr;
    HTREEITEM ti_finished_ = nullptr;
    HTREEITEM ti_scheduled_ = nullptr;
    HTREEITEM ti_queues_ = nullptr;
    HTREEITEM ti_main_queue_ = nullptr;
    std::vector<HTREEITEM> ti_queue_items_;
    std::vector<std::string> tree_queue_names_;
    std::string selected_queue_name_ = "Main Queue";
    HTREEITEM ti_categories_ = nullptr;
    HTREEITEM ti_videos_ = nullptr;
    HTREEITEM ti_music_ = nullptr;
    HTREEITEM ti_docs_ = nullptr;
    HTREEITEM ti_programs_ = nullptr;
    HTREEITEM ti_compressed_ = nullptr;
    HTREEITEM ti_images_ = nullptr;
    HTREEITEM ti_other_ = nullptr;

    bool show_tree_ = true;
    bool show_graph_ = true;
    bool show_drop_basket_ = false;
    int tree_width_ = 210;
    bool dragging_splitter_ = false;
    CDropBasketWnd drop_basket_;
    std::map<std::string, std::unique_ptr<CDownloadProgressDlg>> progress_dlgs_;

    ViewFilter current_view_ = ViewFilter::All;
    SortColumn sort_col_ = SortColumn::DateAdded;
    int sort_dir_ = -1; // -1 desc, 1 asc
    std::string search_query_;

    std::vector<engine::Download> visible_items_;
    std::map<std::string, int> row_index_by_id_;
    bool modal_open_ = false;
    bool force_quit_ = false;
    std::optional<engine::UpdateCheckResult> pending_update_;

    struct UiEvent {
        enum class Type { New, Progress, Complete, Error, Paused, Resumed, Cancelled, Speed, Focus, UpdateCheck };
        Type type;
        engine::Download dl;
        uint64_t speed = 0;
        size_t active_count = 0;
        engine::UpdateCheckResult update_res;
        bool update_show_no_update_msg = false;
    };
    std::mutex event_mtx_;
    std::queue<UiEvent> event_queue_;

    void BuildMenuBar();
    void BuildAccelerators();
    void BuildToolbar();
    void BuildTreeView();
    void BuildListView();
    void BuildBottomPanel();
    void LayoutControls(int width, int height);

    void EnqueueEvent(UiEvent evt);
    void DrainEvents();

    void RefreshAllViews();
    void RebuildList();
    void UpdateRowInPlace(const engine::Download& dl);
    void UpdateTreeBadges();
    void UpdateStatsAndStatusBar();
    bool MatchesView(const engine::Download& dl) const;
    bool MatchesSearch(const engine::Download& dl) const;
    int CategoryImageIndex(const std::string& category) const;

    void ShowAddDialog(const std::string& prefill_url = "", bool schedule = false);
    void ShowBatchDialog();
    void ShowSiteGrabberDialog();
    void ShowQueuesDialog();
    void ShowRefreshUrlDialog();
    void ShowProgressWindowFor(const std::string& id);
    void RebuildQueueTreeNodes();
    void ShowBandwidthScheduleDialog();
    void ShowVerifyHashDialog(const std::wstring& initial_path = L"");
    void ClearCompletedDownloads();
    void SetQuickSpeedLimit(uint64_t bytes_per_sec);
    void UpdateSpeedMenuChecks();
    void ApplyTheme(const std::string& theme_id, bool persist);
    void UpdateThemeMenuChecks();
    void ToggleDropBasket(bool show, bool persist);
    void HandleDroppedUrls(const std::vector<std::string>& urls);
    void HandleDroppedFiles(HDROP hdrop);
    void SaveWindowPreferences();
    void ShowOptionsDialog();
    void ShowExtensionDialog();
    void ShowAboutDialog();
    void ShowContextMenu(POINT screen_pt);
    void RestoreAndFocus();
    void CheckForUpdatesAsync(bool show_no_update_msg);
    void ShowPendingUpdateIfReady();

    std::vector<engine::Download> SelectedDownloads() const;
    void OpenSelectedFile();
    void OpenSelectedFolder();
    void ResumeSelected();
    void StopSelected();
    void DeleteSelected();
    void CopySelectedUrl();
    void ShowSelectedProperties();

    LRESULT HandleListCustomDraw(NMLVCUSTOMDRAW* cd);
};

} // namespace sdl::ui
