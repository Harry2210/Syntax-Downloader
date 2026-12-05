const HOST_NAME = "com.syntaxdownloader";
const MEDIA_DOWNLOAD_MESSAGE = "syntax-downloader:media-download";
const VIDEO_DOWNLOAD_MESSAGE = "syntax-downloader:video-download";

chrome.downloads.onCreated.addListener(handleDownload);

chrome.runtime.onMessage.addListener((message, _sender, sendResponse) => {
  if (message?.type !== MEDIA_DOWNLOAD_MESSAGE && message?.type !== VIDEO_DOWNLOAD_MESSAGE) return false;

  const mediaType = message.mediaType || "video";
  const isYtDlp = message.sourceType === "ytdlp" || isYouTubeVideoPageUrl(message.url);

  if (isYtDlp) {
    if (!isYouTubeVideoPageUrl(message.url)) {
      sendResponse({ ok: false, error: "This YouTube URL is not a supported video page." });
      return false;
    }
    sendToApp({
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

  sendToApp({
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

async function handleDownload(download) {
  try {
    const interceptDownloads = await getInterceptionEnabled();
    if (!interceptDownloads || !isHttpUrl(download.url) || isYouTubeUrl(download.url)) return;

    await sendToApp({
      type: "http",
      link: download.url,
      downloadPage: download.url,
      suggestedName: download.filename
        ? download.filename.split(/[\\/]/).pop()
        : null
    });
    await chrome.downloads.cancel(download.id);
  } catch (error) {
    console.error("Could not hand the browser download to Syntax-Downloader.", error);
  }
}

function getInterceptionEnabled() {
  return new Promise((resolve, reject) => {
    chrome.storage.local.get({ interceptDownloads: true }, (settings) => {
      const error = chrome.runtime.lastError;
      if (error) {
        reject(new Error(error.message));
        return;
      }
      resolve(settings.interceptDownloads);
    });
  });
}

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

function isYouTubeVideoPageUrl(value) {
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
    if (path === "/watch") return Boolean(url.searchParams.get("v"));
    return path.startsWith("/shorts/") || path.startsWith("/live/") || path.startsWith("/embed/");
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
