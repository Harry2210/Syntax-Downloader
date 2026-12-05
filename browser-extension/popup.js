const intercept = document.querySelector("#intercept");
const status = document.querySelector("#status");

chrome.storage.local.get({ interceptDownloads: true }, (settings) => {
  intercept.checked = settings.interceptDownloads;
  status.textContent = "Downloads will be redirected when the app is running.";
});

intercept.addEventListener("change", () => {
  chrome.storage.local.set({ interceptDownloads: intercept.checked });
  status.textContent = intercept.checked
    ? "Download interception enabled."
    : "Browser download interception disabled.";
});
