/**
 * Syntax Downloader — Main Application Logic
 * Classic download-manager interface: menu bar, toolbar, category tree,
 * details list, speed graph, and IDM-style dialogs.
 */

import { NotificationManager } from './components/notification.js';
import { ContextMenu } from './components/context-menu.js';
import { SpeedGraph } from './components/speed-graph.js';
import { appAPI } from './tauri-api.js';

window.appAPI = appAPI;

const APP_VERSION = '1.0.0';
const DEFAULT_UPDATE_FEED = 'https://gist.githubusercontent.com/Harry2210/d461b829673780c2340d6e54b85d51a9/raw/Syntax%2520downloader%2520version.json';
const DESCRIPTION_STORAGE_KEY = 'sdl-descriptions';

class SyntaxDownloaderApp {
  constructor() {
    this.downloads = new Map();
    this.currentView = 'all';
    this.currentSort = 'dateAdded';
    this.sortDir = 'desc';
    this.searchQuery = '';
    this.settings = {};
    this.selectedIds = new Set();
    this.currentSpeed = 0;
    this.backendReady = false;
    this.filenameAuto = true;
    this.descriptions = this._loadDescriptions();
    this.latestUpdateInfo = null;

    this.notifications = null;
    this.contextMenu = null;
    this.speedGraph = null;
    this.dom = {};
    this._speedTimer = null;
  }

  /* ─────────────────────────────────────────────────────────────
     INIT & BOOTSTRAP
     ───────────────────────────────────────────────────────────── */
  async init() {
    this._cacheDom();
    this._initMenus();
    this._initComponents();
    this._bindEvents();
    this._setupTauriListeners();

    await this._loadSettings();
    await this._loadDownloads();

    this._updateSidebarBadges();
    this._updateStatusBar();
    this._updateSortIndicators();

    if (this.settings?.autoCheckUpdates !== false) {
      setTimeout(() => this._handleCheckUpdates(false).catch(() => {}), 2000);
      setInterval(() => {
        if (this.settings?.autoCheckUpdates !== false) {
          this._handleCheckUpdates(false).catch(() => {});
        }
      }, 30 * 60 * 1000);
    }
  }

  _cacheDom() {
    this.dom = {
      app: document.getElementById('app'),
      menubar: document.getElementById('menubar'),
      treePanel: document.getElementById('treePanel'),

      // Toolbar
      tbBtnAdd: document.getElementById('tbBtnAdd'),
      tbBtnStartQueue: document.getElementById('tbBtnStartQueue'),
      tbBtnStopQueue: document.getElementById('tbBtnStopQueue'),
      tbBtnSchedule: document.getElementById('tbBtnSchedule'),
      tbBtnOpenFolder: document.getElementById('tbBtnOpenFolder'),
      tbBtnExtension: document.getElementById('tbBtnExtension'),
      tbBtnOptions: document.getElementById('tbBtnOptions'),
      searchInput: document.getElementById('searchInput'),

      // List
      listHeader: document.getElementById('listHeader'),
      sortCols: document.querySelectorAll('#listHeader .col[data-sort]'),
      downloadList: document.getElementById('downloadList'),
      emptyState: document.getElementById('downloadEmptyState'),

      // Status / graph
      statusCurrentSpeed: document.getElementById('statusCurrentSpeed'),
      statusActiveCount: document.getElementById('statusActiveCount'),
      statusQueuedCount: document.getElementById('statusQueuedCount'),
      statusCompletedCount: document.getElementById('statusCompletedCount'),
      statusTotalCount: document.getElementById('statusTotalCount'),
      statusTodayDownloaded: document.getElementById('statusTodayDownloaded'),
      statusConnectionText: document.getElementById('statusConnectionText'),
      statusVersion: document.getElementById('statusVersion'),
      speedGraph: document.getElementById('speedGraph'),
      bottomPanel: document.getElementById('bottomPanel'),

      // Add dialog
      modalAdd: document.getElementById('modalAdd'),
      inputUrl: document.getElementById('inputUrl'),
      inputSavePath: document.getElementById('inputSavePath'),
      inputFilename: document.getElementById('inputFilename'),
      inputDescription: document.getElementById('inputDescription'),
      inputSegments: document.getElementById('inputSegments'),
      valSegments: document.getElementById('valSegments'),
      inputSha256: document.getElementById('inputSha256'),
      chkSchedule: document.getElementById('chkSchedule'),
      scheduleTimeWrap: document.getElementById('scheduleTimeWrap'),
      inputScheduleTime: document.getElementById('inputScheduleTime'),
      btnPasteUrl: document.getElementById('btnPasteUrl'),
      btnBrowseSaveAs: document.getElementById('btnBrowseSaveAs'),
      btnConfirmAdd: document.getElementById('btnConfirmAdd'),

      // Options dialog
      modalOptions: document.getElementById('modalOptions'),
      setDownloadDir: document.getElementById('setDownloadDir'),
      btnBrowseSettingsDir: document.getElementById('btnBrowseSettingsDir'),
      lblDefaultDir: document.getElementById('lblDefaultDir'),
      setMaxConcurrent: document.getElementById('setMaxConcurrent'),
      setDefaultSegments: document.getElementById('setDefaultSegments'),
      valDefaultSegments: document.getElementById('valDefaultSegments'),
      setSpeedLimit: document.getElementById('setSpeedLimit'),
      setNotifications: document.getElementById('setNotifications'),
      setClipboardMonitor: document.getElementById('setClipboardMonitor'),
      setOrganizeByCategory: document.getElementById('setOrganizeByCategory'),
      setMinToTray: document.getElementById('setMinToTray'),
      setCloseToTray: document.getElementById('setCloseToTray'),
      setStartWithWindows: document.getElementById('setStartWithWindows'),
      setShutdown: document.getElementById('setShutdown'),
      setUpdateFeedUrl: document.getElementById('setUpdateFeedUrl'),
      setAutoCheckUpdates: document.getElementById('setAutoCheckUpdates'),
      btnCheckUpdates: document.getElementById('btnCheckUpdates'),
      updateStatusText: document.getElementById('updateStatusText'),
      btnExportHistory: document.getElementById('btnExportHistory'),
      btnImportHistory: document.getElementById('btnImportHistory'),
      btnSaveSettings: document.getElementById('btnSaveSettings'),
      fileTypesList: document.getElementById('fileTypesList'),
      optionsTabs: document.querySelectorAll('.options-tab'),
      optionsPanels: document.querySelectorAll('.options-panel'),

      // Extension dialog
      modalExtension: document.getElementById('modalExtension'),
      btnDownloadExtZip: document.getElementById('btnDownloadExtZip'),
      btnOpenExtFolder: document.getElementById('btnOpenExtFolder'),

      // Update dialog
      modalUpdateAvailable: document.getElementById('modalUpdateAvailable'),
      updateModalTitle: document.getElementById('updateModalTitle'),
      updateModalHeading: document.getElementById('updateModalHeading'),
      updateModalVersions: document.getElementById('updateModalVersions'),
      updateModalChangelog: document.getElementById('updateModalChangelog'),
      btnDownloadUpdate: document.getElementById('btnDownloadUpdate'),

      // About dialog
      modalAbout: document.getElementById('modalAbout'),
      aboutVersion: document.getElementById('aboutVersion'),

      // Badges
      badgeAll: document.getElementById('badgeAll'),
      badgeDownloading: document.getElementById('badgeDownloading'),
      badgeCompleted: document.getElementById('badgeCompleted'),
      badgeScheduled: document.getElementById('badgeScheduled'),
      badgeMainQueue: document.getElementById('badgeMainQueue'),
      badgeQueues: document.getElementById('badgeQueues'),
      badgeCategories: document.getElementById('badgeCategories'),
      badgeVideos: document.getElementById('badgeVideos'),
      badgeMusic: document.getElementById('badgeMusic'),
      badgeDocuments: document.getElementById('badgeDocuments'),
      badgePrograms: document.getElementById('badgePrograms'),
      badgeCompressed: document.getElementById('badgeCompressed'),
      badgeImages: document.getElementById('badgeImages'),
      badgeOther: document.getElementById('badgeOther')
    };
  }

  _initComponents() {
    this.notifications = new NotificationManager(document.body);
    this.contextMenu = new ContextMenu(document.body);

    if (this.dom.speedGraph) {
      this.speedGraph = new SpeedGraph(this.dom.speedGraph, {
        lineColor: '#0a5ca8',
        gradientTop: 'rgba(42, 111, 176, 0.28)',
        gradientBottom: 'rgba(42, 111, 176, 0.02)',
        gridColor: 'rgba(0, 0, 0, 0.08)',
        labelColor: '#666666',
        textColor: '#0a246a',
        maxPoints: 60,
        padding: { top: 18, right: 10, bottom: 16, left: 42 }
      });
      this.speedGraph.start();
      this.speedGraph.push(0);
      this._speedTimer = setInterval(() => {
        this.speedGraph?.push(this.currentSpeed || 0);
      }, 1000);
    }
  }

  _initMenus() {
    const menubar = this.dom.menubar;
    if (!menubar) return;

    const menus = Array.from(menubar.querySelectorAll('.menu'));
    const closeAll = () => menus.forEach(menu => menu.classList.remove('open'));

    menus.forEach(menu => {
      const title = menu.querySelector('.menu-title');
      title?.addEventListener('click', (event) => {
        event.stopPropagation();
        const wasOpen = menu.classList.contains('open');
        closeAll();
        if (!wasOpen) menu.classList.add('open');
      });

      menu.addEventListener('mouseenter', () => {
        if (menus.some(item => item.classList.contains('open'))) {
          closeAll();
          menu.classList.add('open');
        }
      });
    });

    document.addEventListener('click', (event) => {
      if (!menubar.contains(event.target)) closeAll();
    });

    document.addEventListener('keydown', (event) => {
      if (event.key === 'Escape') closeAll();
    });

    document.addEventListener('keydown', (event) => {
      if (!event.altKey || event.ctrlKey || event.metaKey) return;
      const shortcuts = { t: 'tasks', f: 'file', d: 'downloads', v: 'view', o: 'options', h: 'help' };
      const name = shortcuts[event.key.toLowerCase()];
      if (!name) return;
      const menu = menubar.querySelector(`.menu[data-menu="${name}"]`);
      if (!menu) return;
      event.preventDefault();
      closeAll();
      menu.classList.add('open');
      menu.querySelector('.menu-title')?.focus();
    });

    document.querySelectorAll('[data-action]').forEach(item => {
      item.addEventListener('click', (event) => {
        event.preventDefault();
        event.stopPropagation();
        closeAll();
        this._handleMenuAction(item.dataset.action);
      });
    });

    this._closeMenus = closeAll;
  }

  /* ─────────────────────────────────────────────────────────────
     EVENT BINDINGS
     ───────────────────────────────────────────────────────────── */
  _bindEvents() {
    // Toolbar
    this.dom.tbBtnAdd?.addEventListener('click', () => this.showAddModal());
    this.dom.tbBtnStartQueue?.addEventListener('click', () => this._runBulkAction('resumeAll', 'Queue started'));
    this.dom.tbBtnStopQueue?.addEventListener('click', () => this._runBulkAction('pauseAll', 'Queue stopped'));
    this.dom.tbBtnSchedule?.addEventListener('click', () => this.showAddModal('', true));
    this.dom.tbBtnOpenFolder?.addEventListener('click', () => this._openDefaultFolder());
    this.dom.tbBtnExtension?.addEventListener('click', () => this.showExtensionModal());
    this.dom.tbBtnOptions?.addEventListener('click', () => this.showOptionsModal());

    // Tree navigation
    document.querySelectorAll('.tree-node[data-view]').forEach(node => {
      node.addEventListener('click', (event) => {
        event.stopPropagation();
        this._setView(node.dataset.view);
      });
    });
    document.querySelectorAll('.tree-parent').forEach(parent => {
      parent.addEventListener('click', () => parent.classList.toggle('collapsed'));
    });

    // Sort headers
    this.dom.sortCols.forEach(col => {
      col.addEventListener('click', () => {
        const sort = col.dataset.sort;
        if (this.currentSort === sort) {
          this.sortDir = this.sortDir === 'asc' ? 'desc' : 'asc';
        } else {
          this.currentSort = sort;
          this.sortDir = ['dateAdded', 'totalSize', 'speed'].includes(sort) ? 'desc' : 'asc';
        }
        this._updateSortIndicators();
        this.renderDownloads();
      });
    });

    // Search
    this.dom.searchInput?.addEventListener('input', (event) => {
      this.searchQuery = event.target.value.toLowerCase().trim();
      this.renderDownloads();
    });

    // Modal close controls
    document.querySelectorAll('[data-close-modal]').forEach(button => {
      button.addEventListener('click', () => {
        this._closeModal(button.getAttribute('data-close-modal'));
      });
    });
    document.querySelectorAll('.modal-overlay').forEach(overlay => {
      overlay.addEventListener('click', (event) => {
        if (event.target === overlay) overlay.classList.remove('open');
      });
    });

    // Add dialog
    this.dom.btnPasteUrl?.addEventListener('click', async () => {
      try {
        const text = await navigator.clipboard.readText();
        if (text) {
          this.dom.inputUrl.value = text.trim();
          this._handleUrlInput();
        }
      } catch {
        this.dom.inputUrl.focus();
      }
    });
    this.dom.inputUrl?.addEventListener('input', () => this._handleUrlInput());
    this.dom.inputFilename?.addEventListener('input', () => {
      this.filenameAuto = false;
      const name = this.dom.inputFilename.value.trim();
      if (name) this.dom.inputSavePath.value = this._defaultSavePath(name);
    });
    this.dom.inputSavePath?.addEventListener('input', () => {
      this.filenameAuto = false;
      const base = this._pathBasename(this.dom.inputSavePath.value.trim());
      if (base) this.dom.inputFilename.value = base;
    });
    this.dom.inputSegments?.addEventListener('input', (event) => {
      if (this.dom.valSegments) this.dom.valSegments.textContent = event.target.value;
    });
    this.dom.chkSchedule?.addEventListener('change', (event) => {
      this._toggleSchedule(event.target.checked);
    });
    this.dom.btnBrowseSaveAs?.addEventListener('click', () => this._pickSaveAs());
    this.dom.btnConfirmAdd?.addEventListener('click', () => this._submitAddDownload());

    // Options dialog
    this.dom.btnBrowseSettingsDir?.addEventListener('click', async () => {
      const path = await this._pickDirectory('Choose Default Download Folder');
      if (path) this.dom.setDownloadDir.value = path;
    });
    this.dom.setDefaultSegments?.addEventListener('input', (event) => {
      if (this.dom.valDefaultSegments) this.dom.valDefaultSegments.textContent = event.target.value;
    });
    this.dom.btnSaveSettings?.addEventListener('click', () => this._saveSettings());
    this.dom.btnCheckUpdates?.addEventListener('click', () => this._handleCheckUpdates(true));
    this.dom.btnDownloadUpdate?.addEventListener('click', () => this._handleDownloadUpdate());
    this.dom.btnExportHistory?.addEventListener('click', () => this._exportHistory());
    this.dom.btnImportHistory?.addEventListener('click', () => this._importHistory());

    this.dom.optionsTabs.forEach(tab => {
      tab.addEventListener('click', () => {
        this.dom.optionsTabs.forEach(item => item.classList.remove('active'));
        tab.classList.add('active');
        this.dom.optionsPanels.forEach(panel => {
          panel.classList.toggle('active', panel.dataset.panel === tab.dataset.tab);
        });
      });
    });

    // Extension dialog
    this.dom.btnDownloadExtZip?.addEventListener('click', async () => {
      const result = await window.appAPI?.downloadExtension();
      if (result && result.success) {
        this.notifications.show('Extension package saved to the Downloads folder', 'success');
      } else {
        this.notifications.show(result?.error || 'Failed to download the extension package', 'error');
      }
    });
    this.dom.btnOpenExtFolder?.addEventListener('click', async () => {
      await window.appAPI?.openExtensionFolder();
    });

    // Selection in the details list
    this.dom.downloadList?.addEventListener('click', (event) => {
      const row = event.target.closest('.download-row');
      if (!row) return;
      const id = row.dataset.id;
      if (event.ctrlKey || event.metaKey) {
        if (this.selectedIds.has(id)) this.selectedIds.delete(id);
        else this.selectedIds.add(id);
      } else {
        this.selectedIds.clear();
        this.selectedIds.add(id);
      }
      this._updateSelection();
    });

    this.dom.downloadList?.addEventListener('dblclick', (event) => {
      const row = event.target.closest('.download-row');
      if (!row) return;
      const dl = this.downloads.get(row.dataset.id);
      if (!dl) return;
      if (dl.status === 'complete') this._openFile(dl);
      else if (['paused', 'error', 'cancelled'].includes(dl.status)) this._resumeDownload(dl);
      else this._openFolder(dl);
    });

    this.dom.downloadList?.addEventListener('contextmenu', (event) => {
      const row = event.target.closest('.download-row');
      if (!row) return;
      event.preventDefault();
      const dl = this.downloads.get(row.dataset.id);
      if (!dl) return;
      if (!this.selectedIds.has(dl.id)) {
        this.selectedIds.clear();
        this.selectedIds.add(dl.id);
        this._updateSelection();
      }
      this._showContextMenuForDownload(dl, event.clientX, event.clientY);
    });

    // Keyboard shortcuts
    window.addEventListener('keydown', (event) => {
      const tag = (event.target?.tagName || '').toUpperCase();
      const inField = ['INPUT', 'TEXTAREA', 'SELECT'].includes(tag);
      const modalOpen = !!document.querySelector('.modal-overlay.open');

      if (event.key === 'Escape') {
        document.querySelectorAll('.modal-overlay.open').forEach(modal => modal.classList.remove('open'));
        this._closeMenus?.();
        this.contextMenu?.hide();
        return;
      }
      if (modalOpen) return;
      if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 'n') {
        event.preventDefault();
        this.showAddModal();
        return;
      }
      if (event.key === 'F5') {
        event.preventDefault();
        this._loadDownloads();
        return;
      }
      if (inField || tag === 'BUTTON' || tag === 'A') return;
      if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 'a') {
        event.preventDefault();
        this._selectAll();
        return;
      }
      if (event.key === 'Delete') {
        event.preventDefault();
        this._deleteSelected();
        return;
      }
      if (event.key === 'Enter') {
        event.preventDefault();
        this._openSelected();
      }
    });

    // Drag and drop URLs
    window.addEventListener('dragover', (event) => event.preventDefault());
    window.addEventListener('drop', (event) => {
      event.preventDefault();
      const text = event.dataTransfer.getData('text/uri-list') || event.dataTransfer.getData('text/plain');
      if (text && (text.startsWith('http://') || text.startsWith('https://'))) {
        this.showAddModal(text.trim());
      }
    });

    this.dom.statusVersion?.addEventListener('click', () => this._handleCheckUpdates(true));
  }

  /* ─────────────────────────────────────────────────────────────
     TAURI EVENT LISTENERS
     ───────────────────────────────────────────────────────────── */
  _setupTauriListeners() {
    if (!window.appAPI) return;

    window.appAPI.onDownloadProgress((data) => {
      const dl = this.downloads.get(data.id);
      if (!dl) return;
      const statusChanged = data.status && data.status !== dl.status;
      dl.progress = data.progress ?? dl.progress;
      dl.speed = data.speed ?? dl.speed;
      dl.filename = data.filename ?? dl.filename;
      dl.category = data.category ?? dl.category;
      dl.downloadedSize = data.downloadedSize ?? data.downloaded ?? dl.downloadedSize;
      dl.totalSize = data.totalSize ?? data.total ?? dl.totalSize;
      dl.stage = data.stage ?? dl.stage;
      dl.segments = data.segments || dl.segments;
      dl.status = data.status || dl.status;
      this._updateRow(dl);
      if (statusChanged) {
        this._updateSidebarBadges();
        this._updateStatusBar();
      }
    });

    window.appAPI.onDownloadComplete((dl) => {
      if (!dl?.id) return;
      this.downloads.set(dl.id, dl);
      this._updateRow(dl);
      this._updateSidebarBadges();
      this._updateStatusBar();
      this.notifications.show(`Downloaded: ${dl.filename || 'File'}`, 'success');
    });

    window.appAPI.onDownloadError((data) => {
      const dl = this.downloads.get(data.id);
      if (!dl) return;
      dl.status = 'error';
      dl.stage = 'Error';
      dl.error = data.error;
      dl.speed = 0;
      this._updateRow(dl);
      this._updateSidebarBadges();
      this._updateStatusBar();
      this.notifications.show(`Error downloading ${dl.filename || 'file'}: ${data.error}`, 'error');
    });

    window.appAPI.onDownloadPaused?.((data) => {
      const dl = this.downloads.get(data.id);
      if (!dl) return;
      Object.assign(dl, data);
      dl.status = 'paused';
      dl.speed = 0;
      this._updateRow(dl);
      this._updateSidebarBadges();
      this._updateStatusBar();
    });

    window.appAPI.onDownloadResumed?.((data) => {
      const dl = this.downloads.get(data.id);
      if (!dl) return;
      dl.status = data.status || 'downloading';
      dl.stage = data.status === 'downloading' ? 'Connecting' : 'Queued';
      dl.speed = 0;
      this._updateRow(dl);
      this._updateSidebarBadges();
      this._updateStatusBar();
    });

    window.appAPI.onDownloadCancelled?.((data) => {
      const dl = this.downloads.get(data.id);
      if (!dl) return;
      Object.assign(dl, data);
      dl.status = 'cancelled';
      dl.speed = 0;
      this._updateRow(dl);
      this._updateSidebarBadges();
      this._updateStatusBar();
    });

    const notifiedDownloads = new Set();
    window.appAPI.onNewDownload((dl) => {
      if (!dl || !dl.id) return;
      this.downloads.set(dl.id, dl);
      this.renderDownloads();
      this._updateSidebarBadges();
      this._updateStatusBar();
      if (!notifiedDownloads.has(dl.id) && dl.filename) {
        notifiedDownloads.add(dl.id);
        this.notifications.show(`Downloading: ${dl.filename}`, 'info');
      }
    });

    window.appAPI.onSpeedUpdate((speeds) => {
      this.currentSpeed = speeds.downloadSpeed || 0;
      if (this.dom.statusCurrentSpeed) {
        this.dom.statusCurrentSpeed.textContent = this.formatSpeed(this.currentSpeed);
      }
    });

    window.appAPI.onClipboardUrl?.((data) => this._handleClipboardUrl(data));
  }

  /* ─────────────────────────────────────────────────────────────
     DATA LOADING
     ───────────────────────────────────────────────────────────── */
  async _loadSettings() {
    if (!window.appAPI) return;
    try {
      this.settings = await window.appAPI.getSettings() || {};
      this.backendReady = true;
      this._applySettingsToUi();
    } catch (error) {
      this.backendReady = false;
      console.warn('Error loading settings:', error);
    }
  }

  _applySettingsToUi() {
    const settings = this.settings || {};
    const downloadDir = settings.downloadDir || '';
    const maxSegments = Math.max(1, Math.min(32, Number(settings.maxSegments) || 8));

    if (this.dom.setDownloadDir) this.dom.setDownloadDir.value = downloadDir;
    if (this.dom.lblDefaultDir) this.dom.lblDefaultDir.textContent = downloadDir || 'No folder selected.';
    if (this.dom.inputSegments) {
      this.dom.inputSegments.value = maxSegments;
      if (this.dom.valSegments) this.dom.valSegments.textContent = maxSegments;
    }
    if (this.dom.setMaxConcurrent) {
      this.dom.setMaxConcurrent.value = Math.max(1, Math.min(10, Number(settings.maxConcurrent) || 3));
    }
    if (this.dom.setDefaultSegments) {
      this.dom.setDefaultSegments.value = maxSegments;
      if (this.dom.valDefaultSegments) this.dom.valDefaultSegments.textContent = maxSegments;
    }
    if (this.dom.setSpeedLimit) {
      this.dom.setSpeedLimit.value = Math.round((Number(settings.speedLimit) || 0) / 1024);
    }
    if (this.dom.setNotifications) this.dom.setNotifications.checked = settings.notifications !== false;
    if (this.notifications) this.notifications.enabled = settings.notifications !== false;
    if (this.dom.setClipboardMonitor) this.dom.setClipboardMonitor.checked = settings.clipboardMonitoring === true;
    if (this.dom.setOrganizeByCategory) this.dom.setOrganizeByCategory.checked = settings.organizeByCategory !== false;
    if (this.dom.setMinToTray) this.dom.setMinToTray.checked = settings.startMinimized === true;
    if (this.dom.setCloseToTray) this.dom.setCloseToTray.checked = settings.closeToTray === true;
    if (this.dom.setStartWithWindows) this.dom.setStartWithWindows.checked = settings.startWithWindows === true;
    if (this.dom.setShutdown) this.dom.setShutdown.checked = settings.shutdownAfterComplete === true;
    if (this.dom.setUpdateFeedUrl) {
      this.dom.setUpdateFeedUrl.value = settings.updateFeedUrl || DEFAULT_UPDATE_FEED;
    }
    if (this.dom.setAutoCheckUpdates) {
      this.dom.setAutoCheckUpdates.checked = settings.autoCheckUpdates !== false;
    }
    if (this.dom.aboutVersion) {
      this.dom.aboutVersion.textContent = `Version ${APP_VERSION}`;
    }
    if (this.dom.statusVersion) {
      this.dom.statusVersion.textContent = `Syntax Downloader v${APP_VERSION}`;
    }

    this._renderFileTypes();
  }

  async _pickDirectory(title) {
    try {
      const result = await window.appAPI?.showSaveDialog({ title, properties: ['openDirectory'] });
      if (result && !result.canceled && result.filePaths?.[0]) return result.filePaths[0];
    } catch (error) {
      this.notifications.show(`Could not open the folder picker: ${error.message || error}`, 'error');
    }
    return null;
  }

  async _pickSaveAs() {
    try {
      const defaultPath = this.dom.inputSavePath?.value.trim()
        || this._joinPath(this._defaultSaveDir(), this.dom.inputFilename?.value.trim() || '');
      const result = await window.appAPI?.showSaveFileDialog({
        title: 'Save As',
        defaultPath: defaultPath || undefined
      });
      if (result && !result.canceled && result.filePath) {
        this.dom.inputSavePath.value = result.filePath;
        const base = this._pathBasename(result.filePath);
        if (base) this.dom.inputFilename.value = base;
        this.filenameAuto = false;
      }
    } catch (error) {
      this.notifications.show(`Could not open the save dialog: ${error.message || error}`, 'error');
    }
  }

  async _loadDownloads() {
    if (!window.appAPI) return;
    try {
      const list = await window.appAPI.getDownloads() || [];
      this.downloads.clear();
      list.forEach(dl => this.downloads.set(dl.id, dl));
      this.renderDownloads();
      this._updateSidebarBadges();
      this._updateStatusBar();
    } catch (error) {
      console.warn('Error loading downloads:', error);
      this.notifications.show(`Could not load downloads: ${error.message || error}`, 'error');
    }
  }

  /* ─────────────────────────────────────────────────────────────
     VIEW & LIST RENDERING
     ───────────────────────────────────────────────────────────── */
  _setView(view) {
    this.currentView = view;
    this.selectedIds.clear();
    document.querySelectorAll('.tree-node[data-view]').forEach(node => {
      node.classList.toggle('selected', node.dataset.view === view);
    });
    this.renderDownloads();
  }

  _isUnfinished(dl) {
    return ['downloading', 'queued', 'paused', 'error', 'cancelled'].includes(dl.status);
  }

  _matchesCurrentView(dl) {
    if (this.currentView === 'downloading' || this.currentView === 'queue:main') {
      return this._isUnfinished(dl);
    }
    if (this.currentView === 'completed') return dl.status === 'complete';
    if (this.currentView === 'scheduled') return dl.status === 'scheduled';
    if (this.currentView.startsWith('category:')) {
      return this.getCategory(dl) === this.currentView.split(':')[1];
    }
    return true;
  }

  _matchesSearch(dl) {
    if (!this.searchQuery) return true;
    return (dl.filename || '').toLowerCase().includes(this.searchQuery)
      || (dl.url || '').toLowerCase().includes(this.searchQuery);
  }

  getFilteredDownloads() {
    let list = Array.from(this.downloads.values());
    list = list.filter(dl => this._matchesCurrentView(dl) && this._matchesSearch(dl));

    const direction = this.sortDir === 'asc' ? 1 : -1;
    list.sort((a, b) => {
      switch (this.currentSort) {
        case 'filename':
          return direction * (a.filename || '').localeCompare(b.filename || '');
        case 'status':
          return direction * (a.status || '').localeCompare(b.status || '');
        case 'totalSize':
          return direction * ((Number(a.totalSize) || 0) - (Number(b.totalSize) || 0));
        case 'speed':
          return direction * ((Number(a.speed) || 0) - (Number(b.speed) || 0));
        case 'progress':
          return direction * ((Number(a.progress) || 0) - (Number(b.progress) || 0));
        case 'url':
          return direction * (a.url || '').localeCompare(b.url || '');
        case 'dateAdded':
        default:
          return direction * (new Date(a.dateAdded || 0).getTime() - new Date(b.dateAdded || 0).getTime());
      }
    });
    return list;
  }

  renderDownloads() {
    if (!this.dom.downloadList) return;
    const scrollTop = this.dom.downloadList.scrollTop;
    const items = this.getFilteredDownloads();
    this.dom.downloadList.innerHTML = '';

    if (items.length === 0) {
      this.dom.emptyState.style.display = 'flex';
      this.dom.downloadList.appendChild(this.dom.emptyState);
      this.dom.downloadList.scrollTop = 0;
      return;
    }

    this.dom.emptyState.style.display = 'none';
    const fragment = document.createDocumentFragment();
    items.forEach(dl => fragment.appendChild(this._createRow(dl)));
    this.dom.downloadList.appendChild(fragment);
    this.dom.downloadList.scrollTop = scrollTop;
    this._updateSelection();
  }

  _createRow(dl) {
    const row = document.createElement('div');
    row.className = 'download-row';
    row.dataset.id = dl.id;
    row.dataset.category = this.getCategory(dl);
    row.innerHTML = `
      <div class="cell col-name">${this._categoryIcon(dl)}<span class="file-name"></span></div>
      <div class="cell col-status">
        <div class="status-main"><span class="status-text"></span><span class="status-pct"></span></div>
        <div class="status-bar"><div class="status-bar-fill"></div></div>
      </div>
      <div class="cell col-size"></div>
      <div class="cell col-speed"></div>
      <div class="cell col-time"></div>
      <div class="cell col-desc"></div>
      <div class="cell col-date"></div>
    `;
    this._applyRowState(row, dl);
    return row;
  }

  _applyRowState(row, dl) {
    const progress = Math.min(100, Math.max(0, Math.round(Number(dl.progress) || 0)));
    const info = this._statusInfo(dl);

    row.dataset.status = dl.status || 'unknown';
    row.title = this._downloadPath(dl);

    const nameEl = row.querySelector('.file-name');
    if (nameEl) {
      const name = dl.filename || 'Unknown';
      if (nameEl.textContent !== name) {
        nameEl.textContent = name;
        nameEl.title = name;
      }
    }

    const category = this.getCategory(dl);
    if (row.dataset.category !== category) {
      const iconHost = row.querySelector('.file-icon');
      if (iconHost) iconHost.outerHTML = this._categoryIcon(dl);
      row.dataset.category = category;
    }

    const statusText = row.querySelector('.status-text');
    if (statusText) statusText.textContent = info.text;
    const statusPct = row.querySelector('.status-pct');
    if (statusPct) statusPct.textContent = info.pct;
    const fill = row.querySelector('.status-bar-fill');
    if (fill) {
      fill.style.width = `${info.bar}%`;
      fill.className = `status-bar-fill ${info.cls}`.trim();
    }

    const sizeEl = row.querySelector('.col-size');
    if (sizeEl) sizeEl.textContent = this._rowSize(dl);

    const speedEl = row.querySelector('.col-speed');
    if (speedEl) speedEl.textContent = dl.status === 'downloading' ? this.formatSpeed(dl.speed || 0) : '';

    const etaEl = row.querySelector('.col-time');
    if (etaEl) etaEl.textContent = this._rowEta(dl);

    const descEl = row.querySelector('.col-desc');
    if (descEl) {
      const description = this.descriptions[dl.id] || dl.url || '';
      if (descEl.textContent !== description) {
        descEl.textContent = description;
        descEl.title = description;
      }
    }

    const dateEl = row.querySelector('.col-date');
    if (dateEl) dateEl.textContent = this.formatDate(dl.dateAdded);

    if (progress >= 0 && dl.status === 'downloading' && info.pct === '') {
      if (statusPct) statusPct.textContent = `${progress}%`;
    }
  }

  _statusInfo(dl) {
    const progress = Math.min(100, Math.max(0, Math.round(Number(dl.progress) || 0)));
    switch (dl.status) {
      case 'complete':
        return { text: 'Complete', pct: '100%', bar: 100, cls: 'complete' };
      case 'downloading':
        return { text: dl.stage || 'Downloading', pct: `${progress}%`, bar: progress, cls: '' };
      case 'queued':
        return { text: 'Queued', pct: '', bar: 0, cls: 'queued' };
      case 'paused':
        return { text: 'Paused', pct: `${progress}%`, bar: progress, cls: 'paused' };
      case 'error':
        return { text: 'Error', pct: '', bar: progress, cls: 'error' };
      case 'scheduled':
        return { text: 'Scheduled', pct: '', bar: 0, cls: 'scheduled' };
      case 'cancelled':
        return { text: 'Stopped', pct: '', bar: progress, cls: 'stopped' };
      default:
        return { text: dl.status || 'Unknown', pct: '', bar: progress, cls: 'queued' };
    }
  }

  _rowSize(dl) {
    const total = Number(dl.totalSize) || 0;
    const downloaded = Number(dl.downloadedSize) || 0;
    if (total > 0) return this.formatBytes(total);
    if (downloaded > 0) return this.formatBytes(downloaded);
    return '';
  }

  _rowEta(dl) {
    if (dl.status === 'queued') return 'Waiting';
    if (dl.status !== 'downloading') return '';
    const total = Number(dl.totalSize) || 0;
    const downloaded = Number(dl.downloadedSize) || 0;
    if (total <= 0 || total <= downloaded) return '';
    if (!dl.speed || dl.speed <= 0) return '--:--:--';
    return this.formatEta(total - downloaded, dl.speed);
  }

  _updateRow(dl) {
    if (!dl?.id || !this.dom.downloadList) return;
    const row = this.dom.downloadList.querySelector(`.download-row[data-id="${this._cssEscape(dl.id)}"]`);
    if (!row) {
      if (this._matchesCurrentView(dl) && this._matchesSearch(dl)) this.renderDownloads();
      return;
    }
    if (!this._matchesCurrentView(dl) || !this._matchesSearch(dl)) {
      this.renderDownloads();
      return;
    }
    this._applyRowState(row, dl);
  }

  _updateSelection() {
    if (!this.dom.downloadList) return;
    this.dom.downloadList.querySelectorAll('.download-row').forEach(row => {
      row.classList.toggle('selected', this.selectedIds.has(row.dataset.id));
    });
  }

  _updateSortIndicators() {
    this.dom.sortCols.forEach(col => {
      col.classList.remove('sorted-asc', 'sorted-desc');
      if (col.dataset.sort === this.currentSort) {
        col.classList.add(this.sortDir === 'asc' ? 'sorted-asc' : 'sorted-desc');
      }
    });
  }

  _categoryIcon(dl) {
    const category = this.getCategory(dl);
    const icons = {
      Videos: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><rect x="1.5" y="4" width="13" height="8" rx="1" fill="#e8e2f7" stroke="#6a4ca0" stroke-width="1"/><path d="M6 6l3.5 2L6 10V6z" fill="#6a4ca0"/></svg>',
      Music: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><path d="M6 12V4l6-1.5V10" stroke="#b5651d" stroke-width="1.4"/><circle cx="4.5" cy="12" r="1.8" fill="#d98b3a"/><circle cx="10.5" cy="10" r="1.8" fill="#d98b3a"/></svg>',
      Documents: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><path d="M3.5 1.5h6l3 3v10h-9z" fill="#fff" stroke="#2a6fb0" stroke-width="1"/><path d="M9.5 1.5v3h3" fill="#d9e6f5" stroke="#2a6fb0" stroke-width="1"/><path d="M5.5 7h5M5.5 9h5M5.5 11h3" stroke="#2a6fb0" stroke-width=".9"/></svg>',
      Programs: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><rect x="2" y="3" width="12" height="10" rx="1" fill="#eaf6ea" stroke="#2f7d32" stroke-width="1"/><path d="M2 6h12" stroke="#2f7d32" stroke-width="1"/><circle cx="4" cy="4.5" r=".7" fill="#2f7d32"/><circle cx="6" cy="4.5" r=".7" fill="#2f7d32"/></svg>',
      Compressed: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><rect x="3" y="2" width="10" height="12" fill="#f3e2c7" stroke="#8a6d3b" stroke-width="1"/><path d="M7 2v2h2V2M7 5h2v2H7zM7 8h2v2H7zM7 11h2v2H7z" fill="#8a6d3b"/></svg>',
      Images: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><rect x="1.5" y="2.5" width="13" height="11" fill="#eef7ea" stroke="#2f7d32" stroke-width="1"/><circle cx="5" cy="6" r="1.4" fill="#f2c94c"/><path d="M2 12l4-4 2.5 2.5L11 7l3 5" fill="#7fbf6a"/></svg>',
      Other: '<svg viewBox="0 0 16 16" width="16" height="16" fill="none"><path d="M3.5 1.5h6l3 3v10h-9z" fill="#fff" stroke="#777" stroke-width="1"/><path d="M9.5 1.5v3h3" fill="#e8e8e8" stroke="#777" stroke-width="1"/></svg>'
    };
    return `<span class="file-icon">${icons[category] || icons.Other}</span>`;
  }

  getCategory(dl) {
    if (!dl) return 'Other';
    const category = (dl.category || '').toLowerCase();
    const filename = (dl.filename || dl.url || '').toLowerCase();

    if (category.includes('music') || category.includes('audio') || /\.(mp3|wav|ogg|aac|flac|m4a|wma|alac|aiff)$/i.test(filename)) {
      return 'Music';
    }
    if (category.includes('video') || /\.(mp4|mkv|webm|avi|mov|wmv|flv|m4v|3gp|ts|mpg|mpeg)$/i.test(filename) || dl.isStream) {
      return 'Videos';
    }
    if (category.includes('doc') || /\.(pdf|doc|docx|xls|xlsx|ppt|pptx|txt|rtf|odt|csv|epub)$/i.test(filename)) {
      return 'Documents';
    }
    if (category.includes('compress') || category.includes('archive') || /\.(zip|rar|7z|tar|gz|bz2|xz|tgz|cab|iso)$/i.test(filename)) {
      return 'Compressed';
    }
    if (category.includes('program') || category.includes('app') || /\.(exe|msi|dmg|deb|rpm|appimage|apk|bat|cmd)$/i.test(filename)) {
      return 'Programs';
    }
    if (category.includes('image') || /\.(jpg|jpeg|png|gif|bmp|svg|webp|ico|tiff|psd|ai)$/i.test(filename)) {
      return 'Images';
    }
    return 'Other';
  }

  /* ─────────────────────────────────────────────────────────────
     ACTIONS
     ───────────────────────────────────────────────────────────── */
  _handleMenuAction(action) {
    switch (action) {
      case 'add-download': this.showAddModal(); break;
      case 'schedule-download': this.showAddModal('', true); break;
      case 'start-queue': this._runBulkAction('resumeAll', 'Queue started'); break;
      case 'stop-queue': this._runBulkAction('pauseAll', 'Queue stopped'); break;
      case 'open-folder': this._openDefaultFolder(); break;
      case 'export-history': this._exportHistory(); break;
      case 'import-history': this._importHistory(); break;
      case 'show-extension': this.showExtensionModal(); break;
      case 'check-updates': this._handleCheckUpdates(true); break;
      case 'options': this.showOptionsModal(); break;
      case 'about': this._showAbout(); break;
      case 'privacy': window.appAPI?.openExternal('https://github.com/Harry2210/Syntax-Downloader/blob/main/PRIVACY.md'); break;
      case 'view-all': this._setView('all'); break;
      case 'view-unfinished': this._setView('downloading'); break;
      case 'view-finished': this._setView('completed'); break;
      case 'view-scheduled': this._setView('scheduled'); break;
      case 'toggle-tree': this.dom.app.classList.toggle('hide-tree'); break;
      case 'toggle-graph': this.dom.app.classList.toggle('hide-graph'); break;
      case 'refresh': this._loadDownloads(); break;
      case 'resume-selected': this._resumeSelected(); break;
      case 'stop-selected': this._stopSelected(); break;
      case 'delete-selected': this._deleteSelected(); break;
      case 'open-selected': this._openSelected(); break;
      case 'open-selected-folder': this._openSelectedFolder(); break;
      case 'select-all': this._selectAll(); break;
      case 'exit':
        if (window.appAPI?.quitApp) {
          window.appAPI.quitApp().catch(() => window.appAPI?.closeWindow?.());
        } else {
          window.appAPI?.closeWindow?.();
        }
        break;
      default: break;
    }
  }

  _selectedDownloads() {
    return Array.from(this.selectedIds)
      .map(id => this.downloads.get(id))
      .filter(Boolean);
  }

  _selectAll() {
    this.getFilteredDownloads().forEach(dl => this.selectedIds.add(dl.id));
    this._updateSelection();
  }

  async _runBulkAction(method, message) {
    if (!window.appAPI) return;
    try {
      await window.appAPI[method]();
      this.notifications.show(message, 'info');
    } catch (error) {
      this.notifications.show(`Action failed: ${error.message || error}`, 'error');
    } finally {
      await this._loadDownloads();
    }
  }

  _resumeSelected() {
    const items = this._selectedDownloads();
    if (!items.length) {
      this.notifications.show('Select a download first', 'warning');
      return;
    }
    items.forEach(dl => this._resumeDownload(dl));
  }

  async _resumeDownload(dl) {
    try {
      await window.appAPI?.resumeDownload(dl.id);
    } catch (error) {
      this.notifications.show(`Could not resume download: ${error.message || error}`, 'error');
      await this._loadDownloads();
    }
  }

  _stopSelected() {
    const items = this._selectedDownloads();
    if (!items.length) {
      this.notifications.show('Select a download first', 'warning');
      return;
    }
    items.forEach(dl => {
      if (['complete', 'cancelled'].includes(dl.status)) return;
      window.appAPI?.cancelDownload(dl.id)
        .catch(error => this.notifications.show(`Could not stop download: ${error.message || error}`, 'error'));
    });
  }

  async _deleteSelected() {
    const items = this._selectedDownloads();
    if (!items.length) {
      this.notifications.show('Select a download first', 'warning');
      return;
    }
    const label = items.length === 1 ? `"${items[0].filename || 'this download'}"` : `${items.length} downloads`;
    if (!confirm(`Remove ${label} from the download list?`)) return;

    for (const dl of items) {
      try {
        await window.appAPI?.deleteDownload(dl.id);
        this.downloads.delete(dl.id);
        this.selectedIds.delete(dl.id);
        delete this.descriptions[dl.id];
      } catch (error) {
        this.notifications.show(`Could not delete download: ${error.message || error}`, 'error');
      }
    }
    this._saveDescriptions();
    this.renderDownloads();
    this._updateSidebarBadges();
    this._updateStatusBar();
  }

  _openSelected() {
    const items = this._selectedDownloads();
    if (!items.length) {
      this.notifications.show('Select a download first', 'warning');
      return;
    }
    const complete = items.find(dl => dl.status === 'complete');
    if (complete) this._openFile(complete);
    else this.notifications.show('The selected download is not complete yet', 'info');
  }

  _openSelectedFolder() {
    const items = this._selectedDownloads();
    if (!items.length) {
      this.notifications.show('Select a download first', 'warning');
      return;
    }
    this._openFolder(items[0]);
  }

  _openFile(dl) {
    const path = this._downloadPath(dl);
    window.appAPI?.openFile(path).catch(error => {
      this.notifications.show(`Could not open file: ${error.message || error}`, 'error');
    });
  }

  _openFolder(dl) {
    const target = dl?.saveDir || this.settings?.downloadDir || '';
    window.appAPI?.openFolder(target).catch(error => {
      this.notifications.show(`Could not open folder: ${error.message || error}`, 'error');
    });
  }

  _openDefaultFolder() {
    const folder = this.settings?.downloadDir || '';
    if (!folder) {
      this.notifications.show('No download folder is configured yet', 'warning');
      return;
    }
    window.appAPI?.openFolder(folder).catch(error => {
      this.notifications.show(`Could not open folder: ${error.message || error}`, 'error');
    });
  }

  _showContextMenuForDownload(dl, x, y) {
    const canResume = ['paused', 'error', 'queued', 'cancelled'].includes(dl.status);
    const canStop = !['complete', 'cancelled'].includes(dl.status);
    const isComplete = dl.status === 'complete';

    const items = [
      { label: 'Open file', icon: '', disabled: !isComplete, action: () => this._openFile(dl), shortcut: 'Enter' },
      { label: 'Open folder', icon: '', action: () => this._openFolder(dl) },
      { separator: true },
      { label: 'Resume', icon: '', disabled: !canResume, action: () => this._resumeDownload(dl) },
      { label: 'Stop', icon: '', disabled: !canStop, action: () => window.appAPI?.cancelDownload(dl.id).catch(error => this.notifications.show(`Could not stop download: ${error.message || error}`, 'error')) },
      { label: 'Delete', icon: '', action: () => this._deleteDownload(dl), shortcut: 'Del' },
      { separator: true },
      { label: 'Copy download link', icon: '', action: async () => {
        try {
          await navigator.clipboard.writeText(dl.url);
          this.notifications.show('Download link copied to the clipboard', 'info');
        } catch {
          this.notifications.show('Could not copy the download link', 'error');
        }
      } },
      { label: 'Download properties...', icon: '', action: () => this._showProperties(dl) }
    ];

    this.contextMenu.show(x, y, items);
  }

  async _deleteDownload(dl) {
    if (!confirm(`Remove "${dl.filename || 'this download'}" from the download list?`)) return;
    try {
      await window.appAPI?.deleteDownload(dl.id);
      this.downloads.delete(dl.id);
      this.selectedIds.delete(dl.id);
      delete this.descriptions[dl.id];
      this._saveDescriptions();
      this.renderDownloads();
      this._updateSidebarBadges();
      this._updateStatusBar();
    } catch (error) {
      this.notifications.show(`Could not delete download: ${error.message || error}`, 'error');
    }
  }

  _showProperties(dl) {
    const overlay = document.createElement('div');
    overlay.className = 'modal-overlay open';
    overlay.innerHTML = `
      <div class="modal idm-dialog dialog-properties">
        <div class="dialog-titlebar">
          <span>Download properties</span>
          <button class="dialog-close" data-props-close title="Close">&times;</button>
        </div>
        <div class="dialog-body">
          <div class="property-grid">
            <span>File name:</span><strong>${this.escapeHtml(dl.filename || 'Unknown')}</strong>
            <span>URL:</span><strong class="property-url">${this.escapeHtml(dl.url || '')}</strong>
            <span>Save to:</span><strong>${this.escapeHtml(dl.saveDir || '')}</strong>
            <span>Status:</span><strong>${this.escapeHtml(dl.status || '')}</strong>
            <span>Size:</span><strong>${this.escapeHtml(this.formatBytes(dl.totalSize || dl.downloadedSize || 0))}</strong>
            <span>Downloaded:</span><strong>${this.escapeHtml(this.formatBytes(dl.downloadedSize || 0))}</strong>
            <span>Connections:</span><strong>${(dl.segments && dl.segments.length) || dl.maxSegments || 1}</strong>
            <span>Date added:</span><strong>${this.escapeHtml(this.formatDate(dl.dateAdded))}</strong>
            <span>Date completed:</span><strong>${this.escapeHtml(this.formatDate(dl.dateCompleted))}</strong>
            <span>Checksum:</span><strong>${dl.expectedSha256 ? (dl.hashVerified ? 'SHA-256 verified' : 'SHA-256 not verified') : 'Not set'}</strong>
          </div>
        </div>
        <div class="dialog-footer">
          <button class="btn btn-primary" data-props-close>OK</button>
        </div>
      </div>
    `;
    document.body.appendChild(overlay);
    const close = () => overlay.remove();
    overlay.querySelectorAll('[data-props-close]').forEach(button => button.addEventListener('click', close));
    overlay.addEventListener('click', (event) => {
      if (event.target === overlay) close();
    });
  }

  /* ─────────────────────────────────────────────────────────────
     ADD DOWNLOAD DIALOG
     ───────────────────────────────────────────────────────────── */
  _handleClipboardUrl(data) {
    const url = (data?.url || '').trim();
    if (!/^https?:\/\//i.test(url)) return;
    for (const download of this.downloads.values()) {
      if (download.url === url) return;
    }
    if (document.querySelector('.modal-overlay.open')) {
      if (
        this.dom.modalAdd?.classList.contains('open') &&
        !this.dom.inputUrl.value.trim()
      ) {
        this.dom.inputUrl.value = url;
        this.filenameAuto = true;
        this._handleUrlInput();
        this.dom.inputUrl.focus();
      }
      return;
    }
    this.showAddModal(url);
    this.dom.inputUrl.select();
    this.notifications.show('Download link detected in the clipboard', 'info', 3500);
  }

  showAddModal(prefillUrl = '', schedule = false) {
    this.dom.modalAdd?.classList.add('open');
    this.filenameAuto = true;
    this.dom.inputUrl.value = prefillUrl;
    this.dom.inputFilename.value = '';
    this.dom.inputDescription.value = '';
    this.dom.inputSha256.value = '';
    this.dom.inputSavePath.value = this._defaultSavePath('');

    const segments = Math.max(1, Math.min(32, Number(this.settings?.maxSegments) || 8));
    if (this.dom.inputSegments) {
      this.dom.inputSegments.value = segments;
      if (this.dom.valSegments) this.dom.valSegments.textContent = segments;
    }

    if (this.dom.chkSchedule) this.dom.chkSchedule.checked = !!schedule;
    this._toggleSchedule(!!schedule);
    if (!schedule) this.dom.inputScheduleTime.value = '';

    if (prefillUrl) this._handleUrlInput();
    this.dom.inputUrl.focus();
  }

  _toggleSchedule(show) {
    if (!this.dom.scheduleTimeWrap) return;
    this.dom.scheduleTimeWrap.classList.toggle('visible', show);
    this.dom.scheduleTimeWrap.style.display = show ? 'grid' : 'none';
    if (show && !this.dom.inputScheduleTime.value) {
      const date = new Date(Date.now() + 3600000);
      date.setMinutes(date.getMinutes() - date.getTimezoneOffset());
      this.dom.inputScheduleTime.value = date.toISOString().slice(0, 16);
    }
  }

  _defaultSaveDir() {
    return (this.settings?.downloadDir || '').replace(/[\\/]+$/, '');
  }

  _categoryFolderFor(filename) {
    if (this.settings?.organizeByCategory === false) return '';
    const match = String(filename || '').toLowerCase().match(/\.[a-z0-9]+$/);
    if (!match) return '';
    const extension = match[0];
    const categories = this.settings?.categories || {};
    for (const entry of Object.values(categories)) {
      const extensions = Array.isArray(entry?.extensions) ? entry.extensions : [];
      if (extensions.some(ext => String(ext).toLowerCase() === extension)) {
        return entry.dir || entry.name || '';
      }
    }
    return categories.other?.dir || 'Other';
  }

  _defaultSavePath(filename) {
    const base = this._defaultSaveDir();
    const folder = filename ? this._categoryFolderFor(filename) : '';
    const directory = folder ? this._joinPath(base, folder) : base;
    return this._joinPath(directory, filename || '');
  }

  _joinPath(directory, filename) {
    if (!directory) return filename || '';
    if (!filename) return directory + (directory.includes('\\') ? '\\' : '/');
    const separator = directory.includes('\\') ? '\\' : '/';
    return directory.replace(/[\\/]+$/, '') + separator + filename;
  }

  _pathBasename(path) {
    if (!path) return '';
    const normalized = path.replace(/\//g, '\\');
    const index = normalized.lastIndexOf('\\');
    return index >= 0 ? normalized.slice(index + 1) : normalized;
  }

  _handleUrlInput() {
    if (!this.filenameAuto) return;
    const url = this.dom.inputUrl.value.trim();
    if (!url) return;
    try {
      const parsed = new URL(url);
      const name = decodeURIComponent(parsed.pathname.split('/').pop().split('?')[0]);
      if (name) {
        this.dom.inputFilename.value = name;
        this.dom.inputSavePath.value = this._defaultSavePath(name);
      }
    } catch {
      // The URL is still incomplete.
    }
  }

  async _submitAddDownload() {
    const url = this.dom.inputUrl.value.trim();
    if (!url) {
      this.notifications.show('Please enter a download URL', 'warning');
      return;
    }

    let parsed;
    try {
      parsed = new URL(url);
    } catch {
      this.notifications.show('Please enter a valid HTTP or HTTPS URL', 'warning');
      return;
    }
    if (!['http:', 'https:'].includes(parsed.protocol)) {
      this.notifications.show('Only HTTP and HTTPS downloads are supported', 'warning');
      return;
    }

    const savePath = this.dom.inputSavePath.value.trim();
    let saveDir = this._defaultSaveDir();
    let pathFilename = '';
    if (savePath) {
      const normalized = savePath.replace(/\//g, '\\');
      const lastSlash = normalized.lastIndexOf('\\');
      if (lastSlash >= 0) {
        saveDir = normalized.slice(0, lastSlash);
        pathFilename = normalized.slice(lastSlash + 1);
      } else {
        pathFilename = normalized;
      }
    }

    const typedFilename = (pathFilename || this.dom.inputFilename.value.trim()).trim();
    if (!this.filenameAuto && !typedFilename) {
      this.notifications.show('Please enter a file name', 'warning');
      return;
    }
    const filename = this.filenameAuto ? '' : typedFilename;
    const maxSegments = Math.max(1, Math.min(32, parseInt(this.dom.inputSegments.value, 10) || 8));
    const sha256 = (this.dom.inputSha256.value || '').trim();
    if (sha256 && !/^[a-f0-9]{64}$/i.test(sha256)) {
      this.notifications.show('The SHA-256 value must be 64 hexadecimal characters', 'warning');
      return;
    }

    const isScheduled = !!this.dom.chkSchedule?.checked;
    const scheduleValue = isScheduled ? (this.dom.inputScheduleTime?.value || '') : '';
    if (isScheduled) {
      if (!scheduleValue) {
        this.notifications.show('Choose a date and time for the scheduled download', 'warning');
        return;
      }
      if (new Date(scheduleValue).getTime() <= Date.now()) {
        this.notifications.show('The scheduled time must be in the future', 'warning');
        return;
      }
    }

    const description = (this.dom.inputDescription.value || '').trim();
    const button = this.dom.btnConfirmAdd;
    if (button) button.disabled = true;

    try {
      const dl = await window.appAPI?.addDownload(url, filename, saveDir, {
        maxSegments,
        startImmediate: !isScheduled,
        scheduleTime: isScheduled ? scheduleValue : null,
        sha256
      });

      this._closeModal('modalAdd');
      this.notifications.show(`Download added: ${typedFilename || 'Accelerating...'}`, 'success');

      if (dl) {
        this.downloads.set(dl.id, dl);
        if (description) {
          this.descriptions[dl.id] = description;
          this._saveDescriptions();
        }
        this.renderDownloads();
        this._updateSidebarBadges();
        this._updateStatusBar();
      } else {
        await this._loadDownloads();
      }
    } catch (error) {
      this.notifications.show(`Error starting download: ${error.message || error}`, 'error');
    } finally {
      if (button) button.disabled = false;
    }
  }

  /* ─────────────────────────────────────────────────────────────
     OPTIONS DIALOG
     ───────────────────────────────────────────────────────────── */
  showOptionsModal() {
    this._applySettingsToUi();
    this.dom.modalOptions?.classList.add('open');
  }

  async _saveSettings() {
    const folder = this.dom.setDownloadDir?.value.trim() || this.settings?.downloadDir || '';
    const maxConcurrent = Math.max(1, Math.min(10, parseInt(this.dom.setMaxConcurrent?.value, 10) || 3));
    const maxSegments = Math.max(1, Math.min(32, parseInt(this.dom.setDefaultSegments?.value, 10) || 8));
    const speedLimitKb = Math.max(0, parseInt(this.dom.setSpeedLimit?.value, 10) || 0);

    const updated = {
      ...this.settings,
      downloadDir: folder,
      maxConcurrent,
      maxSegments,
      speedLimit: speedLimitKb * 1024,
      notifications: !!this.dom.setNotifications?.checked,
      clipboardMonitoring: !!this.dom.setClipboardMonitor?.checked,
      organizeByCategory: this.dom.setOrganizeByCategory
        ? !!this.dom.setOrganizeByCategory.checked
        : this.settings?.organizeByCategory !== false,
      startMinimized: !!this.dom.setMinToTray?.checked,
      closeToTray: !!this.dom.setCloseToTray?.checked,
      startWithWindows: !!this.dom.setStartWithWindows?.checked,
      shutdownAfterComplete: !!this.dom.setShutdown?.checked,
      updateFeedUrl: this.dom.setUpdateFeedUrl ? this.dom.setUpdateFeedUrl.value.trim() : (this.settings?.updateFeedUrl || DEFAULT_UPDATE_FEED),
      autoCheckUpdates: this.dom.setAutoCheckUpdates ? !!this.dom.setAutoCheckUpdates.checked : (this.settings?.autoCheckUpdates !== false),
      theme: 'light'
    };

    const button = this.dom.btnSaveSettings;
    if (button) button.disabled = true;
    try {
      this.settings = await window.appAPI?.updateSettings(updated) || updated;
      if (window.appAPI?.setClipboardMonitoring) {
        await window.appAPI.setClipboardMonitoring(!!updated.clipboardMonitoring).catch(() => {});
      }
      this._applySettingsToUi();
      this._closeModal('modalOptions');
      this.notifications.show('Options saved', 'success');
    } catch (error) {
      this.notifications.show(`Could not save options: ${error.message || error}`, 'error');
    } finally {
      if (button) button.disabled = false;
    }
  }

  _renderFileTypes() {
    if (!this.dom.fileTypesList) return;
    const categories = this.settings?.categories || {};
    const entries = Object.values(categories);
    if (!entries.length) {
      this.dom.fileTypesList.innerHTML = '<div class="form-hint" style="margin-left:0;">No categories are configured.</div>';
      return;
    }
    this.dom.fileTypesList.innerHTML = entries.map(category => {
      const extensions = (category.extensions || []).join('  ') || 'Any other file';
      return `<div class="filetype-row"><div class="filetype-name">${this.escapeHtml(category.name || 'Other')}</div><div class="filetype-ext">${this.escapeHtml(extensions)}</div></div>`;
    }).join('');
  }

  /* ─────────────────────────────────────────────────────────────
     EXTENSION / ABOUT / HISTORY
     ───────────────────────────────────────────────────────────── */
  showExtensionModal() {
    this.dom.modalExtension?.classList.add('open');
  }

  _showAbout() {
    if (this.dom.aboutVersion) this.dom.aboutVersion.textContent = `Version ${APP_VERSION}`;
    this.dom.modalAbout?.classList.add('open');
  }

  async _exportHistory() {
    try {
      const result = await window.appAPI?.showSaveFileDialog({
        title: 'Export Download History',
        defaultPath: 'syntax-downloads.json',
        filters: [{ name: 'JSON', extensions: ['json'] }]
      });
      if (!result || result.canceled || !result.filePath) return;
      const exported = await window.appAPI?.exportDownloads(result.filePath);
      this.notifications.show(`Exported ${exported?.count ?? 0} download(s)`, 'success');
    } catch (error) {
      this.notifications.show(`Could not export history: ${error.message || error}`, 'error');
    }
  }

  async _importHistory() {
    try {
      const result = await window.appAPI?.showOpenDialog({
        title: 'Import Download History',
        filters: [{ name: 'JSON', extensions: ['json'] }]
      });
      if (!result || result.canceled || !result.filePaths?.[0]) return;
      const imported = await window.appAPI?.importDownloads(result.filePaths[0]);
      await this._loadDownloads();
      this.notifications.show(`Imported ${imported?.count ?? 0} download(s)`, 'success');
    } catch (error) {
      this.notifications.show(`Could not import history: ${error.message || error}`, 'error');
    }
  }

  /* ─────────────────────────────────────────────────────────────
     STATUS & BADGES
     ───────────────────────────────────────────────────────────── */
  _updateSidebarBadges() {
    const all = Array.from(this.downloads.values());
    const count = (predicate) => all.filter(predicate).length;
    const setBadge = (element, value) => {
      if (element) element.textContent = value > 0 ? value : '';
    };

    const unfinished = count(dl => this._isUnfinished(dl));

    setBadge(this.dom.badgeAll, all.length);
    setBadge(this.dom.badgeDownloading, unfinished);
    setBadge(this.dom.badgeCompleted, count(dl => dl.status === 'complete'));
    setBadge(this.dom.badgeScheduled, count(dl => dl.status === 'scheduled'));
    setBadge(this.dom.badgeMainQueue, unfinished);
    setBadge(this.dom.badgeQueues, unfinished);
    setBadge(this.dom.badgeCategories, all.length);

    setBadge(this.dom.badgeVideos, count(dl => this.getCategory(dl) === 'Videos'));
    setBadge(this.dom.badgeMusic, count(dl => this.getCategory(dl) === 'Music'));
    setBadge(this.dom.badgeDocuments, count(dl => this.getCategory(dl) === 'Documents'));
    setBadge(this.dom.badgePrograms, count(dl => this.getCategory(dl) === 'Programs'));
    setBadge(this.dom.badgeCompressed, count(dl => this.getCategory(dl) === 'Compressed'));
    setBadge(this.dom.badgeImages, count(dl => this.getCategory(dl) === 'Images'));
    setBadge(this.dom.badgeOther, count(dl => this.getCategory(dl) === 'Other'));
  }

  _updateStatusBar() {
    const all = Array.from(this.downloads.values());
    const active = all.filter(dl => dl.status === 'downloading');
    const queued = all.filter(dl => dl.status === 'queued');
    const completed = all.filter(dl => dl.status === 'complete');

    if (this.dom.statusActiveCount) this.dom.statusActiveCount.textContent = active.length;
    if (this.dom.statusQueuedCount) this.dom.statusQueuedCount.textContent = queued.length;
    if (this.dom.statusCompletedCount) this.dom.statusCompletedCount.textContent = completed.length;
    if (this.dom.statusTotalCount) this.dom.statusTotalCount.textContent = all.length;

    if (this.dom.statusCurrentSpeed) {
      this.dom.statusCurrentSpeed.textContent = this.formatSpeed(this.currentSpeed);
    }
    if (this.dom.statusConnectionText) {
      this.dom.statusConnectionText.textContent = this.backendReady ? 'Ready' : 'Connecting...';
    }

    let todayBytes = 0;
    const today = new Date().toDateString();
    all.forEach(dl => {
      if (dl.status === 'complete' && dl.dateCompleted && new Date(dl.dateCompleted).toDateString() === today) {
        todayBytes += (Number(dl.totalSize) || Number(dl.downloadedSize) || 0);
      }
    });
    if (this.dom.statusTodayDownloaded) {
      this.dom.statusTodayDownloaded.textContent = this.formatBytes(todayBytes);
    }

    document.title = `Syntax Downloader - ${all.length} download${all.length === 1 ? '' : 's'}`;
  }

  /* ─────────────────────────────────────────────────────────────
     MODALS
     ───────────────────────────────────────────────────────────── */
  _closeModal(modalId) {
    const element = document.getElementById(modalId);
    if (element) element.classList.remove('open');
  }

  /* ─────────────────────────────────────────────────────────────
     FORMATTERS & HELPERS
     ───────────────────────────────────────────────────────────── */
  escapeHtml(value) {
    return String(value ?? '')
      .replaceAll('&', '&amp;')
      .replaceAll('<', '&lt;')
      .replaceAll('>', '&gt;')
      .replaceAll('"', '&quot;')
      .replaceAll("'", '&#39;');
  }

  formatBytes(bytes) {
    const value = Number(bytes) || 0;
    if (value <= 0) return '0 B';
    const units = ['B', 'KB', 'MB', 'GB', 'TB'];
    const index = Math.min(units.length - 1, Math.floor(Math.log(value) / Math.log(1024)));
    return `${parseFloat((value / Math.pow(1024, index)).toFixed(1))} ${units[index]}`;
  }

  formatSpeed(bytesPerSecond) {
    const value = Number(bytesPerSecond) || 0;
    if (value <= 0) return '0 KB/s';
    return `${this.formatBytes(value)}/s`;
  }

  formatEta(remainingBytes, speed) {
    if (!speed || speed <= 0 || !remainingBytes || remainingBytes <= 0) return '--:--:--';
    const seconds = Math.round(remainingBytes / speed);
    const hours = Math.floor(seconds / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);
    const secs = seconds % 60;
    return [hours, minutes, secs].map(part => String(part).padStart(2, '0')).join(':');
  }

  formatDate(value) {
    if (!value) return '';
    const date = new Date(value);
    if (Number.isNaN(date.getTime())) return '';
    return date.toLocaleString();
  }

  _downloadPath(dl) {
    if (!dl) return '';
    if (!dl.saveDir) return dl.filename || '';
    return this._joinPath(dl.saveDir, dl.filename || '');
  }

  _cssEscape(value) {
    if (window.CSS?.escape) return CSS.escape(String(value));
    return String(value).replace(/["\\]/g, '\\$&');
  }

  _loadDescriptions() {
    try {
      const raw = localStorage.getItem(DESCRIPTION_STORAGE_KEY);
      const parsed = raw ? JSON.parse(raw) : {};
      return parsed && typeof parsed === 'object' ? parsed : {};
    } catch {
      return {};
    }
  }

  _saveDescriptions() {
    try {
      localStorage.setItem(DESCRIPTION_STORAGE_KEY, JSON.stringify(this.descriptions));
    } catch {
      // Descriptions are a convenience; ignore storage failures.
    }
  }

  /* ─────────────────────────────────────────────────────────────
     UPDATE CHECK
     ───────────────────────────────────────────────────────────── */
  _isVersionNewer(remote, current) {
    const parse = value => (value || '').replace(/^[vV]/, '').split(/[+-]/)[0].split('.').map(number => parseInt(number, 10) || 0);
    const remoteParts = parse(remote);
    const currentParts = parse(current);
    const length = Math.max(remoteParts.length, currentParts.length);
    for (let i = 0; i < length; i++) {
      const remoteValue = remoteParts[i] || 0;
      const currentValue = currentParts[i] || 0;
      if (remoteValue > currentValue) return true;
      if (remoteValue < currentValue) return false;
    }
    return false;
  }

  async _handleCheckUpdates(manual = false) {
    if (manual && this.dom.btnCheckUpdates) {
      this.dom.btnCheckUpdates.disabled = true;
      this.dom.btnCheckUpdates.textContent = 'Checking...';
    }
    try {
      let result = null;

      // Try the frontend first so the WebView can use its own network stack.
      try {
        const feedUrl = (this.settings?.updateFeedUrl || DEFAULT_UPDATE_FEED).trim();
        let clean = feedUrl.replace(/ /g, '%20');
        const rawIndex = clean.indexOf('/raw/');
        if (rawIndex !== -1 && clean.includes('gist.githubusercontent.com')) {
          const afterRaw = clean.slice(rawIndex + 5);
          const slashIndex = afterRaw.indexOf('/');
          if (slashIndex === 40) {
            clean = clean.slice(0, rawIndex) + '/raw/' + afterRaw.slice(slashIndex + 1);
          }
        }
        if (clean.includes('gist.githubusercontent.com') && clean.includes('Syntax%20downloader') && !clean.includes('Syntax%2520downloader')) {
          clean = clean.replace('Syntax%20downloader', 'Syntax%2520downloader');
        }
        const targetUrl = `${clean}${clean.includes('?') ? '&' : '?'}_t=${Date.now()}`;
        const controller = new AbortController();
        const timeoutId = setTimeout(() => controller.abort(), 5000);
        const response = await fetch(targetUrl, { signal: controller.signal, cache: 'no-store' });
        clearTimeout(timeoutId);
        if (response.ok) {
          const payload = await response.json();
          const remoteVersion = (payload.version || '').trim();
          result = {
            updateAvailable: this._isVersionNewer(remoteVersion, APP_VERSION),
            currentVersion: APP_VERSION,
            remoteVersion,
            name: payload.name || '',
            pubDate: payload.pub_date || payload.pubDate || '',
            downloadUrl: payload.downloadUrl || '',
            installerUrl: payload.installerUrl || '',
            changelog: payload.changelog || [],
            feedUrl: clean
          };
        }
      } catch (fetchError) {
        console.warn('Frontend update check failed, trying the backend:', fetchError);
      }

      if (!result && window.appAPI?.checkForUpdates) {
        result = await window.appAPI.checkForUpdates();
      }
      if (!result) throw new Error('Could not reach the update server');

      this.latestUpdateInfo = result;
      if (result.updateAvailable) {
        if (this.dom.updateModalHeading) {
          this.dom.updateModalHeading.textContent = result.name || `Syntax Downloader v${result.remoteVersion} is available.`;
        }
        if (this.dom.updateModalVersions) {
          this.dom.updateModalVersions.textContent = `Current: v${result.currentVersion} \u2192 Latest: v${result.remoteVersion}`;
        }
        if (this.dom.updateModalChangelog) {
          if (Array.isArray(result.changelog) && result.changelog.length > 0) {
            this.dom.updateModalChangelog.innerHTML = `<ul>${result.changelog.map(item => `<li>${this.escapeHtml(item)}</li>`).join('')}</ul>`;
          } else {
            this.dom.updateModalChangelog.textContent = 'Performance improvements and bug fixes.';
          }
        }
        this.dom.modalUpdateAvailable?.classList.add('open');
        if (this.dom.updateStatusText) {
          this.dom.updateStatusText.textContent = `Update available: v${result.remoteVersion}`;
        }
      } else if (manual) {
        this.notifications?.show(`You're up to date (v${result.currentVersion || APP_VERSION})`, 'success');
        if (this.dom.updateStatusText) {
          this.dom.updateStatusText.textContent = `You're using the latest version (v${result.currentVersion || APP_VERSION}).`;
        }
      }
    } catch (error) {
      if (manual) {
        this.notifications?.show(`Could not check for updates: ${error.message || error}`, 'error');
        if (this.dom.updateStatusText) {
          this.dom.updateStatusText.textContent = `Update check failed: ${error.message || error}`;
        }
      }
    } finally {
      if (manual && this.dom.btnCheckUpdates) {
        this.dom.btnCheckUpdates.disabled = false;
        this.dom.btnCheckUpdates.textContent = 'Check Now';
      }
    }
  }

  _handleDownloadUpdate() {
    const url = this.latestUpdateInfo?.installerUrl || this.latestUpdateInfo?.downloadUrl;
    if (url) window.appAPI?.openExternal(url);
    else window.appAPI?.openExternal('https://github.com/Harry2210/Syntax-Downloader/releases/latest');
    this._closeModal('modalUpdateAvailable');
  }
}

document.addEventListener('DOMContentLoaded', () => {
  const app = new SyntaxDownloaderApp();
  app.init();
  window.syntaxApp = app;
});
