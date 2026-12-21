const HOST_NAME = "com.syntaxdownloader";
const MEDIA_DOWNLOAD_MESSAGE = "syntax-downloader:media-download";
const VIDEO_DOWNLOAD_MESSAGE = "syntax-downloader:video-download";

const handledDownloadIds = new Set();
const bypassedDownloadUrls = new Set();
let interceptDownloads = true;
let disabledSites = [];

chrome.storage.local.get({ interceptDownloads: true, disabledSites: [] }, (settings) => {
  interceptDownloads = settings.interceptDownloads !== false;
  disabledSites = Array.isArray(settings.disabledSites) ? settings.disabledSites : [];
});

chrome.storage.onChanged.addListener((changes, areaName) => {
  if (areaName !== "local") return;
  if (changes.interceptDownloads) {
    interceptDownloads = changes.interceptDownloads.newValue !== false;
  }
  if (changes.disabledSites) {
    disabledSites = Array.isArray(changes.disabledSites.newValue) ? changes.disabledSites.newValue : [];
  }
});

// onCreated fires as soon as a download begins. Pausing and cancelling it
// synchronously here stops it before any meaningful data is written.
chrome.downloads.onCreated.addListener(handleDownloadCreated);

chrome.runtime.onMessage.addListener((message, _sender, sendResponse) => {
  if (message?.type !== MEDIA_DOWNLOAD_MESSAGE && message?.type !== VIDEO_DOWNLOAD_MESSAGE) return false;

  const mediaType = message.mediaType || "video";
  const isYtDlp = message.sourceType === "ytdlp" || isYouTubePageUrl(message.url);

  if (isYtDlp) {
    if (!isYouTubePageUrl(message.url)) {
      sendResponse({ ok: false, error: "This YouTube URL is not a supported page." });
      return false;
    }
    sendMedia({
      type: "ytdlp",
      link: message.url,
      downloadPage: message.pageUrl,
      suggestedName: message.suggestedName
    }).then(
      () => sendResponse({ ok: true }),
      (error) => sendResponse({ ok: false, error: error.message })
    );
    return true;
  }

  if (!isAllowedMediaUrl(message.url, mediaType)) {
    sendResponse({ ok: false, error: "This media does not expose a supported direct URL." });
    return false;
  }

  sendMedia({
    type: "http",
    link: message.url,
    downloadPage: message.pageUrl,
    suggestedName: message.suggestedName,
    silentAdd: true,
    silentStart: true
  }).then(
    () => sendResponse({ ok: true }),
    (error) => sendResponse({ ok: false, error: error.message })
  );
  return true;
});

// ---------------------------------------------------------------------------
// Context menu + keyboard shortcut
// ---------------------------------------------------------------------------

chrome.runtime.onInstalled.addListener(() => {
  chrome.contextMenus.removeAll(() => {
    chrome.contextMenus.create({
      id: "sdm-send-media",
      title: "Send to Syntax-Downloader",
      contexts: ["video", "audio", "link"]
    });
    chrome.contextMenus.create({
      id: "sdm-send-page",
      title: "Send this page to Syntax-Downloader",
      contexts: ["page"]
    });
  });
});

chrome.contextMenus.onClicked.addListener((info, tab) => {
  const pageUrl = tab?.url || info.pageUrl || null;
  if (info.menuItemId === "sdm-send-page") {
    if (pageUrl) sendPageToApp(pageUrl);
    return;
  }
  const target = info.srcUrl || info.linkUrl;
  if (!target) return;
  sendMedia({
    type: isYouTubePageUrl(target) ? "ytdlp" : "http",
    link: target,
    downloadPage: pageUrl,
    suggestedName: null
  }).catch((error) => {
    console.error("Could not send the link to Syntax-Downloader.", error);
  });
});

chrome.commands.onCommand.addListener((command) => {
  if (command !== "send-current-page") return;
  chrome.tabs.query({ active: true, currentWindow: true }, (tabs) => {
    const url = tabs[0]?.url;
    if (url) sendPageToApp(url);
  });
});

function sendPageToApp(url) {
  if (!isYouTubePageUrl(url)) return Promise.resolve();
  return sendMedia({
    type: "ytdlp",
    link: url,
    downloadPage: url,
    suggestedName: null
  }).catch((error) => {
    console.error("Could not send the page to Syntax-Downloader.", error);
  });
}

// ---------------------------------------------------------------------------
// Download interception
// ---------------------------------------------------------------------------

function handleDownloadCreated(download) {
  if (!shouldIntercept(download)) return;
  interceptDownload(download);
}

function shouldIntercept(download) {
  if (!interceptDownloads) return false;
  if (!download?.url) return false;
  if (download.byExtensionId && download.byExtensionId === chrome.runtime.id) return false;
  if (isSiteDisabled(download.url)) return false;
  if (handledDownloadIds.has(download.id)) return false;
  if (bypassedDownloadUrls.has(download.url)) return false;
  if (!isHttpUrl(download.url) || isYouTubeUrl(download.url)) return false;
  return true;
}

function isSiteDisabled(value) {
  try {
    return disabledSites.includes(new URL(value).hostname.toLowerCase());
  } catch {
    return false;
  }
}

function interceptDownload(download) {
  // Mark the download and stop it synchronously, before any async work, so the
  // browser does not start downloading while native messaging is in flight.
  handledDownloadIds.add(download.id);
  setTimeout(() => handledDownloadIds.delete(download.id), 30000);

  stopDownload(download.id);

  const item = {
    type: "http",
    link: download.url,
    downloadPage: download.referrer || download.url,
    suggestedName: download.filename
      ? download.filename.split(/[\\/]/).pop()
      : null
  };

  sendToApp(item).catch((error) => {
    console.error("Could not hand the browser download to Syntax-Downloader.", error);
    restoreDownload(item);
  });
}

function stopDownload(id) {
  // Both calls are wrapped because the download may already have finished or
  // been cancelled by the user. Reading lastError prevents Chrome from
  // reporting "Unchecked runtime.lastError: Download must be in progress".
  try {
    chrome.downloads.pause(id, () => void chrome.runtime.lastError);
  } catch {
    // The download may already be gone.
  }

  try {
    chrome.downloads.cancel(id, () => void chrome.runtime.lastError);
  } catch {
    // The download may already be gone.
  }
}

function restoreDownload(item) {
  // If the app rejected the download, put it back in the browser instead of
  // silently dropping it. The bypass prevents us from intercepting our own
  // re-download.
  bypassedDownloadUrls.add(item.link);
  setTimeout(() => bypassedDownloadUrls.delete(item.link), 30000);

  try {
    chrome.downloads.download(
      {
        url: item.link,
        filename: item.suggestedName || undefined,
        conflictAction: "uniquify",
        saveAs: false
      },
      () => {
        if (chrome.runtime.lastError) {
          bypassedDownloadUrls.delete(item.link);
          console.error("Could not restore the browser download.", chrome.runtime.lastError.message);
        }
      }
    );
  } catch (error) {
    bypassedDownloadUrls.delete(item.link);
    console.error("Could not restore the browser download.", error);
  }
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

function isHttpUrl(value) {
  try {
    const url = new URL(value);
    return url.protocol === "http:" || url.protocol === "https:";
  } catch {
    return false;
  }
}

function isYouTubeUrl(value) {
  try {
    const host = new URL(value).hostname.toLowerCase();
    return host === "youtube.com" ||
      host.endsWith(".youtube.com") ||
      host === "youtu.be" ||
      host.endsWith(".youtu.be") ||
      host === "youtube-nocookie.com" ||
      host.endsWith(".youtube-nocookie.com") ||
      host === "googlevideo.com" ||
      host.endsWith(".googlevideo.com");
  } catch {
    return true;
  }
}

function isYouTubePageUrl(value) {
  if (!isHttpUrl(value)) return false;
  try {
    const url = new URL(value);
    const host = url.hostname.toLowerCase();
    const isYtHost = host === "youtube.com" ||
      host.endsWith(".youtube.com") ||
      host === "youtu.be" ||
      host.endsWith(".youtu.be") ||
      host === "youtube-nocookie.com" ||
      host.endsWith(".youtube-nocookie.com");
    if (!isYtHost) return false;

    if (host === "youtu.be" || host.endsWith(".youtu.be")) {
      return url.pathname.split("/").filter(Boolean).length > 0;
    }

    const path = url.pathname.toLowerCase();
    const segments = url.pathname.split("/").filter(Boolean);
    if (path === "/watch") return Boolean(url.searchParams.get("v"));
    if (path === "/playlist") return Boolean(url.searchParams.get("list"));
    if (path.startsWith("/shorts/") || path.startsWith("/live/") || path.startsWith("/embed/")) {
      return true;
    }
    // Channel pages: /@name, /channel/UC..., /c/name, /user/name
    if (segments.length >= 1 && segments[0].startsWith("@")) return true;
    return ["channel", "c", "user"].includes(segments[0]?.toLowerCase()) && segments.length >= 2;
  } catch {
    return false;
  }
}

function isAllowedMediaUrl(value, mediaType) {
  if (!isHttpUrl(value)) return false;
  if (mediaType !== "video" || isYouTubeUrl(value)) return false;

  const path = new URL(value).pathname.toLowerCase();
  return !/\.(m3u8|mpd|m4s|ism|isml)$/.test(path);
}

// ---------------------------------------------------------------------------
// Native messaging
// ---------------------------------------------------------------------------

function showBadge(text, color) {
  try {
    chrome.action.setBadgeBackgroundColor({ color });
    chrome.action.setBadgeText({ text });
    setTimeout(() => chrome.action.setBadgeText({ text: "" }), 2500);
  } catch {
    // Badge is best effort.
  }
}

function sendMedia(item) {
  return sendToApp(item).then(
    () => showBadge("\u2713", "#2e7d32"),
    (error) => {
      showBadge("!", "#c62828");
      throw error;
    }
  );
}

function sendToApp(item) {
  return new Promise((resolve, reject) => {
    let native;
    let settled = false;

    const finish = (error) => {
      if (settled) return;
      settled = true;
      try {
        native?.disconnect();
      } catch {
        // The native port may already be disconnected.
      }
      if (error) reject(error);
      else resolve();
    };

    try {
      native = chrome.runtime.connectNative(HOST_NAME);
      native.onMessage.addListener((response) => {
        if (response?.content?.isError) {
          finish(new Error(response.content.payload || "The app rejected the download."));
        } else if (response?.content?.payload === "true") {
          finish();
        } else {
          finish(new Error("The app did not confirm the download."));
        }
      });
      native.onDisconnect.addListener(() => {
        const message = chrome.runtime.lastError?.message;
        finish(new Error(message || "The native messaging host disconnected."));
      });
      native.postMessage({
        id: `B_${crypto.randomUUID ? crypto.randomUUID() : Date.now()}`,
        content: {
          action: "add",
          isError: false,
          payload: JSON.stringify({
            items: [{
              type: item.type || "http",
              link: item.link,
              downloadPage: item.downloadPage || null,
              suggestedName: item.suggestedName || null,
              headers: {}
            }],
            options: {
              silentAdd: item.silentAdd === true,
              silentStart: item.silentStart === true
            }
          })
        }
      });
    } catch (error) {
      finish(error);
    }
  });
}
