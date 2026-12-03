const statusDot = document.getElementById('statusDot');
const statusText = document.getElementById('statusText');
const headerSubtitle = document.getElementById('headerSubtitle');
const messageEl = document.getElementById('message');
const quickForm = document.getElementById('quickDownloadForm');
const quickUrl = document.getElementById('quickUrl');
const quickSegments = document.getElementById('quickSegments');
const quickDownloadBtn = document.getElementById('quickDownloadBtn');
const scanPageBtn = document.getElementById('scanPageBtn');
const openAppBtn = document.getElementById('openAppBtn');
const excludeSiteBtn = document.getElementById('excludeSiteBtn');
const filePicker = document.getElementById('filePicker');
const fileList = document.getElementById('fileList');
const pickerTitle = document.getElementById('pickerTitle');
const pickerFilter = document.getElementById('pickerFilter');
const pickerCats = document.getElementById('pickerCats');
const selectAllFiles = document.getElementById('selectAllFiles');
const downloadSelectedBtn = document.getElementById('downloadSelectedBtn');
const activePanel = document.getElementById('activePanel');
const activeCount = document.getElementById('activeCount');
const downloadList = document.getElementById('downloadList');
const dlTabs = document.getElementById('dlTabs');
const resumeAllBtn = document.getElementById('resumeAllBtn');
const pauseAllBtn = document.getElementById('pauseAllBtn');

const settingInputs = {
  enabled: document.getElementById('setEnabled'),
  interceptDownloads: document.getElementById('setIntercept'),
  showFloatingButton: document.getElementById('setFloating'),
  altClickIntercept: document.getElementById('setAltClick')
};
const setSpeedProfile = document.getElementById('setSpeedProfile');
const setExcludedDomains = document.getElementById('setExcludedDomains');
const setCatchTypes = document.getElementById('setCatchTypes');

let statusTimer = null;
let statusRefreshing = false;
let statusMisses = 0;
let pageFiles = [];
let selectedUrls = new Set();
let activePickerCategory = 'all';
let pickerSearchQuery = '';
let activeDlFilter = 'active';
let cachedDownloads = [];
let currentSettings = null;
let currentTabHost = '';

function sendMessage(type, payload = {}) {
  return new Promise((resolve) => {
    chrome.runtime.sendMessage({ type, ...payload }, (response) => {
      const error = chrome.runtime.lastError;
      resolve(error ? { ok: false, error: error.message } : (response || {}));
    });
  });
}

function sendTabMessage(tabId, type, payload = {}) {
  return new Promise((resolve) => {
    chrome.tabs.sendMessage(tabId, { type, ...payload }, (response) => {
      const error = chrome.runtime.lastError;
      resolve(error ? { ok: false, error: error.message } : (response || {}));
    });
  });
}

function showMessage(text, kind = '') {
  messageEl.textContent = text || '';
  messageEl.className = `message${kind ? ` ${kind}` : ''}`;
}

function escapeHtml(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#39;');
}

function formatSize(bytes) {
  const value = Number(bytes) || 0;
  if (value <= 0) return '—';
  const units = ['B', 'KB', 'MB', 'GB', 'TB'];
  let size = value;
  let index = 0;
  while (size >= 1024 && index < units.length - 1) {
    size /= 1024;
    index += 1;
  }
  const rounded = size >= 100 || index === 0 ? Math.round(size) : size.toFixed(1);
  return `${rounded} ${units[index]}`;
}

function formatSpeed(bytes) {
  const value = Number(bytes) || 0;
  return value > 0 ? `${formatSize(value)}/s` : '—';
}

function formatEta(totalBytes, downloadedBytes, speed) {
  const remaining = Math.max(0, (Number(totalBytes) || 0) - (Number(downloadedBytes) || 0));
  if (!speed || speed <= 0 || remaining <= 0) return '';
  const sec = Math.round(remaining / speed);
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  const s = sec % 60;
  const pad = (n) => String(n).padStart(2, '0');
  return h > 0 ? `${h}:${pad(m)}:${pad(s)}` : `${m}:${pad(s)}`;
}

function statusLabel(status) {
  const labels = {
    downloading: 'Downloading',
    queued: 'Queued',
    paused: 'Paused',
    scheduled: 'Scheduled',
    error: 'Error',
    cancelled: 'Stopped',
    complete: 'Complete'
  };
  return labels[status] || status || 'Unknown';
}

function setConnected(connected, activeDownloads = 0, totalSpeed = 0, version = '') {
  statusDot.classList.toggle('connected', connected);
  statusDot.classList.toggle('disconnected', !connected);
  if (!connected) {
    statusText.textContent = 'Not connected';
    headerSubtitle.textContent = 'Desktop app offline';
    return;
  }
  if (activeDownloads > 0 && totalSpeed > 0) {
    statusText.textContent = `Active ${activeDownloads} · ${formatSpeed(totalSpeed)}`;
  } else if (activeDownloads > 0) {
    statusText.textContent = `Active ${activeDownloads}`;
  } else {
    statusText.textContent = 'Connected';
  }
  headerSubtitle.textContent = version ? `Native C++ Engine v${version}` : 'Native C++ download accelerator';
}

async function refreshStatus() {
  if (statusRefreshing) return;
  statusRefreshing = true;
  try {
    const [statusResponse, downloadsResponse] = await Promise.all([
      sendMessage('GET_STATUS'),
      sendMessage('GET_DOWNLOADS')
    ]);
    const status = statusResponse.status || {};
    if (typeof statusResponse.connected === 'boolean') {
      statusMisses = 0;
      setConnected(
        statusResponse.connected,
        Number(status.activeDownloads) || 0,
        Number(statusResponse.totalSpeed ?? status.totalSpeed) || 0,
        statusResponse.version || status.version || ''
      );
    } else {
      // No answer from the background worker yet. Never claim the desktop app
      // is offline when the extension itself has not replied.
      statusMisses += 1;
      if (statusMisses >= 2) {
        statusText.textContent = 'Extension starting...';
        headerSubtitle.textContent = 'Reconnecting to the extension worker';
      }
    }
    // `null` means the app could not be reached on this probe; keep showing
    // the last known list instead of flashing an empty one.
    if (Array.isArray(downloadsResponse.downloads)) {
      cachedDownloads = downloadsResponse.downloads;
      renderDownloads(cachedDownloads);
    }
  } finally {
    statusRefreshing = false;
  }
}

function isHostExcluded(host, list) {
  if (!host || !Array.isArray(list)) return false;
  return list.some((entry) => {
    const clean = String(entry).trim().toLowerCase().replace(/^\*\./, '').replace(/^\./, '');
    return clean && (host === clean || host.endsWith(`.${clean}`));
  });
}

function updateExcludeButton() {
  if (!excludeSiteBtn) return;
  if (!currentTabHost) {
    excludeSiteBtn.disabled = true;
    excludeSiteBtn.textContent = 'Exclude site';
    excludeSiteBtn.classList.remove('is-excluded');
    return;
  }
  excludeSiteBtn.disabled = false;
  const excluded = isHostExcluded(currentTabHost, currentSettings?.excludedDomains || []);
  excludeSiteBtn.textContent = excluded ? 'Include site' : 'Exclude site';
  excludeSiteBtn.classList.toggle('is-excluded', excluded);
}

async function loadSettings() {
  const response = await sendMessage('GET_SETTINGS');
  const settings = response.settings || {};
  currentSettings = settings;
  for (const [key, input] of Object.entries(settingInputs)) {
    if (input) input.checked = settings[key] !== false;
  }
  if (setSpeedProfile) setSpeedProfile.value = settings.speedProfile || 'high';
  if (setExcludedDomains) setExcludedDomains.value = (settings.excludedDomains || []).join(', ');
  if (setCatchTypes) setCatchTypes.value = (settings.catchFileTypes || []).join(', ');
  updateExcludeButton();
}

async function updateSetting(patch) {
  const response = await sendMessage('UPDATE_SETTINGS', { settings: patch });
  if (response.error) {
    showMessage(response.error, 'error');
    await loadSettings();
  } else if (response.settings) {
    currentSettings = response.settings;
    updateExcludeButton();
  }
}

function filenameFromUrl(url) {
  try {
    const parsed = new URL(url);
    const raw = parsed.pathname.split('/').filter(Boolean).pop() || 'download';
    try {
      return decodeURIComponent(raw);
    } catch {
      return raw;
    }
  } catch {
    return 'download';
  }
}

function isValidHttpUrl(value) {
  try {
    return ['http:', 'https:'].includes(new URL(value).protocol);
  } catch {
    return false;
  }
}

/* ---------- Page file picker ---------- */

function filteredPageFiles() {
  return pageFiles.filter((item) => {
    if (activePickerCategory !== 'all' && (item.category || 'other') !== activePickerCategory) {
      return false;
    }
    if (pickerSearchQuery) {
      const hay = `${item.filename || ''} ${item.url || ''} ${item.type || ''}`.toLowerCase();
      if (!hay.includes(pickerSearchQuery)) return false;
    }
    return true;
  });
}

function updateSelectAllLabel() {
  const visible = filteredPageFiles();
  const visibleSelected = visible.filter((item) => selectedUrls.has(item.url)).length;
  const allSelected = visible.length > 0 && visibleSelected === visible.length;
  selectAllFiles.textContent = allSelected ? 'Clear all' : 'Select all';

  const totalSelected = pageFiles.filter((item) => selectedUrls.has(item.url)).length;
  downloadSelectedBtn.textContent = totalSelected
    ? `Download selected (${totalSelected})`
    : 'Download selected';
  downloadSelectedBtn.disabled = totalSelected === 0;
}

function renderPageFiles() {
  filePicker.hidden = pageFiles.length === 0;
  const visible = filteredPageFiles();
  pickerTitle.textContent = `Files on this page (${visible.length}/${pageFiles.length})`;
  fileList.innerHTML = visible.length
    ? visible
        .map((item) => {
          const name = item.filename || filenameFromUrl(item.url);
          const meta = item.type || (item.isStream ? 'Stream' : 'File');
          return `
            <label class="file-row" title="${escapeHtml(item.url)}">
              <input type="checkbox" data-url="${escapeHtml(item.url)}" ${selectedUrls.has(item.url) ? 'checked' : ''}>
              <span class="file-info">
                <span class="file-name">${escapeHtml(name)}</span>
                <span class="file-meta">${escapeHtml(meta)}</span>
              </span>
            </label>
          `;
        })
        .join('')
    : '<div class="file-row"><span class="file-meta">No files match this filter.</span></div>';
  updateSelectAllLabel();
}

fileList?.addEventListener('change', (event) => {
  const input = event.target.closest('input[data-url]');
  if (!input) return;
  const url = input.dataset.url;
  if (input.checked) selectedUrls.add(url);
  else selectedUrls.delete(url);
  updateSelectAllLabel();
});

selectAllFiles?.addEventListener('click', () => {
  const visible = filteredPageFiles();
  const allSelected = visible.length > 0 && visible.every((item) => selectedUrls.has(item.url));
  for (const item of visible) {
    if (allSelected) selectedUrls.delete(item.url);
    else selectedUrls.add(item.url);
  }
  renderPageFiles();
});

pickerFilter?.addEventListener('input', () => {
  pickerSearchQuery = pickerFilter.value.trim().toLowerCase();
  renderPageFiles();
});

pickerCats?.addEventListener('click', (event) => {
  const chip = event.target.closest('button[data-cat]');
  if (!chip) return;
  activePickerCategory = chip.dataset.cat;
  pickerCats.querySelectorAll('.chip').forEach((el) => el.classList.toggle('active', el === chip));
  renderPageFiles();
});

downloadSelectedBtn?.addEventListener('click', async () => {
  const items = pageFiles.filter((item) => selectedUrls.has(item.url));
  if (items.length === 0) return;
  downloadSelectedBtn.disabled = true;
  showMessage(`Sending ${items.length} file${items.length === 1 ? '' : 's'}...`);
  try {
    const tabs = await chrome.tabs.query({ active: true, currentWindow: true });
    const pageUrl = tabs[0]?.url || '';
    const result = await sendMessage('BATCH_DOWNLOAD', { items, referrer: pageUrl, pageUrl });
    if (result.ok) {
      const queued = Number(result.data?.queued) || items.length;
      showMessage(`Queued ${queued} file${queued === 1 ? '' : 's'}.`, 'success');
      await refreshStatus();
    } else {
      showMessage(result.error || 'Could not queue the selected files.', 'error');
    }
  } finally {
    updateSelectAllLabel();
  }
});

/* ---------- Downloads Panel ---------- */

function renderDownloads(downloads) {
  activePanel.hidden = downloads.length === 0;
  const activeOnly = downloads.filter((d) => !['complete', 'cancelled'].includes(d.status));
  activeCount.textContent = downloads.length ? `(${activeOnly.length} active / ${downloads.length})` : '';

  let filtered = downloads;
  if (activeDlFilter === 'active') {
    filtered = activeOnly;
  } else if (activeDlFilter === 'complete') {
    filtered = downloads.filter((d) => d.status === 'complete');
  }

  filtered = [...filtered]
    .sort((a, b) => {
      const rank = (s) => (s === 'downloading' ? 0 : s === 'queued' ? 1 : 2);
      const diff = rank(a.status) - rank(b.status);
      if (diff !== 0) return diff;
      return String(b.dateAdded || '').localeCompare(String(a.dateAdded || ''));
    })
    .slice(0, 12);

  downloadList.innerHTML = filtered.length
    ? filtered
        .map((download) => {
          const progress = Math.max(0, Math.min(100, Number(download.progress) || 0));
          const pct = Math.round(progress);
          const canPause = ['downloading', 'queued', 'scheduled'].includes(download.status);
          const canResume = ['paused', 'error', 'cancelled'].includes(download.status);
          const canCancel = ['downloading', 'queued', 'paused', 'scheduled'].includes(download.status);
          const eta = download.status === 'downloading'
            ? formatEta(download.totalSize, download.downloadedSize, download.speed)
            : '';
          const speedPart = download.status === 'downloading' ? formatSpeed(download.speed) : '';
          const metaRight = [speedPart, eta].filter(Boolean).join(' · ') || `${pct}%`;

          return `
            <div class="download-row">
              <div class="download-top">
                <span class="download-name" title="${escapeHtml(download.filename)}">${escapeHtml(download.filename || 'Download')}</span>
                <span class="download-status status-${escapeHtml(download.status)}">${escapeHtml(statusLabel(download.status))}</span>
              </div>
              <div class="progress"><div class="progress-bar" style="width:${progress}%"></div></div>
              <div class="download-meta">
                <span>${formatSize(download.downloadedSize)} / ${formatSize(download.totalSize)}</span>
                <span>${escapeHtml(metaRight)}</span>
                <div class="dl-btns">
                  ${canPause ? `<button type="button" class="mini-btn" data-action="pause" data-id="${escapeHtml(download.id)}">Pause</button>` : ''}
                  ${canResume ? `<button type="button" class="mini-btn" data-action="resume" data-id="${escapeHtml(download.id)}">${download.status === 'error' ? 'Retry' : 'Start'}</button>` : ''}
                  ${canCancel ? `<button type="button" class="mini-btn" data-action="cancel" data-id="${escapeHtml(download.id)}">Stop</button>` : ''}
                </div>
              </div>
            </div>
          `;
        })
        .join('')
    : '<div class="download-row"><span class="file-meta">No downloads in this tab.</span></div>';
}

dlTabs?.addEventListener('click', (event) => {
  const tab = event.target.closest('button[data-filter]');
  if (!tab) return;
  activeDlFilter = tab.dataset.filter;
  dlTabs.querySelectorAll('.dl-tab').forEach((el) => el.classList.toggle('active', el === tab));
  renderDownloads(cachedDownloads);
});

resumeAllBtn?.addEventListener('click', async () => {
  await sendMessage('RESUME_ALL');
  await refreshStatus();
});

pauseAllBtn?.addEventListener('click', async () => {
  await sendMessage('PAUSE_ALL');
  await refreshStatus();
});

downloadList?.addEventListener('click', async (event) => {
  const button = event.target.closest('button[data-action]');
  if (!button) return;
  const action = button.dataset.action;
  button.disabled = true;
  const map = {
    pause: 'PAUSE_DOWNLOAD',
    resume: 'RESUME_DOWNLOAD',
    cancel: 'CANCEL_DOWNLOAD'
  };
  const response = await sendMessage(map[action], { id: button.dataset.id });
  if (response.error) showMessage(response.error, 'error');
  await refreshStatus();
});

/* ---------- Quick download & Actions ---------- */

quickForm.addEventListener('submit', async (event) => {
  event.preventDefault();
  const url = quickUrl.value.trim();
  if (!isValidHttpUrl(url)) {
    showMessage('Enter a valid http:// or https:// URL.', 'error');
    return;
  }

  quickDownloadBtn.disabled = true;
  showMessage('Sending to Syntax Downloader...');
  try {
    const segVal = Number(quickSegments?.value);
    const response = await sendMessage('QUICK_DOWNLOAD', {
      url,
      filename: filenameFromUrl(url),
      maxSegments: Number.isFinite(segVal) && segVal > 0 ? segVal : undefined
    });
    if (response.ok) {
      showMessage('Added to the download queue.', 'success');
      quickUrl.value = '';
      await refreshStatus();
    } else {
      showMessage(response.error || 'Could not add the download.', 'error');
    }
  } finally {
    quickDownloadBtn.disabled = false;
  }
});

scanPageBtn.addEventListener('click', async () => {
  scanPageBtn.disabled = true;
  showMessage('Scanning this page...');
  try {
    const tabs = await chrome.tabs.query({ active: true, currentWindow: true });
    const tab = tabs[0];
    if (!tab?.id || !/^https?:\/\//i.test(tab.url || '')) {
      showMessage('Open a normal web page before scanning.', 'error');
      return;
    }

    const [scan, netStreams] = await Promise.all([
      sendTabMessage(tab.id, 'SCAN_PAGE_RESOURCES'),
      sendMessage('GET_DETECTED_STREAMS', { tabId: tab.id })
    ]);
    const domItems = scan && !scan.error && Array.isArray(scan.items) ? scan.items : [];
    const sniffed = Array.isArray(netStreams?.streams) ? netStreams.streams : [];

    const mergedMap = new Map();
    for (const item of [...sniffed, ...domItems]) {
      if (item?.url && !mergedMap.has(item.url)) mergedMap.set(item.url, item);
    }
    pageFiles = [...mergedMap.values()];
    if (pageFiles.length === 0) {
      selectedUrls.clear();
      filePicker.hidden = true;
      showMessage(
        scan?.error
          ? 'Reload the page so the extension can scan it, then try again.'
          : 'No downloadable files were found on this page.',
        'error'
      );
      return;
    }

    selectedUrls = new Set(pageFiles.map((item) => item.url));
    activePickerCategory = 'all';
    pickerSearchQuery = '';
    if (pickerFilter) pickerFilter.value = '';
    pickerCats?.querySelectorAll('.chip').forEach((el) => el.classList.toggle('active', el.dataset.cat === 'all'));
    renderPageFiles();
    showMessage(`${pageFiles.length} file${pageFiles.length === 1 ? '' : 's'} found. Uncheck anything you do not want.`);
  } finally {
    scanPageBtn.disabled = false;
  }
});

openAppBtn.addEventListener('click', async () => {
  openAppBtn.disabled = true;
  showMessage('Opening Syntax Downloader...');
  try {
    const response = await sendMessage('OPEN_APP');
    if (response.ok) {
      showMessage('Syntax Downloader is in the foreground.', 'success');
      await refreshStatus();
    } else {
      showMessage('Could not launch the desktop app. Is it installed?', 'error');
    }
  } finally {
    openAppBtn.disabled = false;
  }
});

excludeSiteBtn?.addEventListener('click', async () => {
  if (!currentTabHost || !currentSettings) return;
  const list = [...(currentSettings.excludedDomains || [])];
  const excluded = isHostExcluded(currentTabHost, list);
  const next = excluded
    ? list.filter((entry) => {
        const clean = String(entry).trim().toLowerCase().replace(/^\*\./, '').replace(/^\./, '');
        return clean !== currentTabHost && !currentTabHost.endsWith(`.${clean}`);
      })
    : [...new Set([...list, currentTabHost])];

  if (setExcludedDomains) setExcludedDomains.value = next.join(', ');
  await updateSetting({ excludedDomains: next });
  showMessage(
    excluded ? `Included ${currentTabHost}` : `Excluded ${currentTabHost} from interception`,
    'success'
  );
});

for (const [key, input] of Object.entries(settingInputs)) {
  input?.addEventListener('change', () => updateSetting({ [key]: input.checked }));
}

setSpeedProfile?.addEventListener('change', () => {
  updateSetting({ speedProfile: setSpeedProfile.value });
});

setExcludedDomains?.addEventListener('change', () => {
  const list = setExcludedDomains.value
    .split(',')
    .map((s) => s.trim().toLowerCase())
    .filter(Boolean);
  updateSetting({ excludedDomains: list });
});

setCatchTypes?.addEventListener('change', () => {
  const list = setCatchTypes.value
    .split(',')
    .map((s) => s.trim().toLowerCase())
    .filter((s) => s === '*' || s.startsWith('.'));
  updateSetting({ catchFileTypes: list });
});

document.addEventListener('DOMContentLoaded', async () => {
  try {
    const tabs = await chrome.tabs.query({ active: true, currentWindow: true });
    const url = tabs[0]?.url || '';
    if (/^https?:\/\//i.test(url)) {
      currentTabHost = new URL(url).hostname.toLowerCase();
    }
  } catch {
    currentTabHost = '';
  }

  await Promise.allSettled([refreshStatus(), loadSettings()]);
  statusTimer = setInterval(refreshStatus, 2500);
});

window.addEventListener('unload', () => {
  if (statusTimer) clearInterval(statusTimer);
});
