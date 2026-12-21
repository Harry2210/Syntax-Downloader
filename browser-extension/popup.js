const intercept = document.querySelector("#intercept");
const siteEnabled = document.querySelector("#site-enabled");
const sendPage = document.querySelector("#send-page");
const status = document.querySelector("#status");

let activeTab = null;
let activeHost = null;

chrome.storage.local.get({ interceptDownloads: true }, (settings) => {
  intercept.checked = settings.interceptDownloads !== false;
  status.textContent = "Downloads will be redirected when the app is running.";
});

intercept.addEventListener("change", () => {
  chrome.storage.local.set({ interceptDownloads: intercept.checked });
  status.textContent = intercept.checked
    ? "Download interception enabled."
    : "Browser download interception disabled.";
});

chrome.tabs.query({ active: true, currentWindow: true }, (tabs) => {
  activeTab = tabs[0] || null;
  try {
    activeHost = new URL(activeTab.url).hostname.toLowerCase();
  } catch {
    activeHost = null;
  }
  if (!activeHost) {
    siteEnabled.disabled = true;
    return;
  }
  chrome.storage.local.get({ disabledSites: [] }, (settings) => {
    const disabled = Array.isArray(settings.disabledSites) ? settings.disabledSites : [];
    siteEnabled.checked = !disabled.includes(activeHost);
  });
});

siteEnabled.addEventListener("change", () => {
  if (!activeHost) return;
  chrome.storage.local.get({ disabledSites: [] }, (settings) => {
    const disabled = new Set(Array.isArray(settings.disabledSites) ? settings.disabledSites : []);
    if (siteEnabled.checked) {
      disabled.delete(activeHost);
    } else {
      disabled.add(activeHost);
    }
    chrome.storage.local.set({ disabledSites: Array.from(disabled) });
    status.textContent = siteEnabled.checked
      ? `Buttons enabled on ${activeHost}.`
      : `Buttons disabled on ${activeHost}.`;
  });
});

function isYouTubeHost(host) {
  if (!host) return false;
  return host === "youtube.com" ||
    host.endsWith(".youtube.com") ||
    host === "youtu.be" ||
    host.endsWith(".youtu.be") ||
    host === "youtube-nocookie.com" ||
    host.endsWith(".youtube-nocookie.com");
}

sendPage.addEventListener("click", () => {
  const url = activeTab?.url;
  if (!url) {
    status.textContent = "No page to send.";
    return;
  }
  if (!isYouTubeHost(activeHost)) {
    status.textContent = "Open a YouTube video, playlist or channel page first.";
    return;
  }
  sendPage.disabled = true;
  chrome.runtime.sendMessage({
    type: "syntax-downloader:media-download",
    mediaType: "video",
    sourceType: "ytdlp",
    url,
    pageUrl: url
  }, (response) => {
    sendPage.disabled = false;
    const error = chrome.runtime.lastError;
    if (error || !response?.ok) {
      status.textContent = error?.message || response?.error || "Could not send this page.";
      return;
    }
    status.textContent = "Sent to Syntax-Downloader.";
  });
});
