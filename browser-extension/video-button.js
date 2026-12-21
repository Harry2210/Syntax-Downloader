(() => {
  const messageType = "syntax-downloader:media-download";
  const buttonWidth = 92;
  const buttonHeight = 34;
  const mediaButtons = new Map();
  const observedMedia = new Set();
  const visibleMedia = new Set();
  let animationFrame = 0;
  let siteEnabled = true;

  function applyDisabledSites(sites) {
    const disabled = Array.isArray(sites) ? sites : [];
    siteEnabled = !disabled.includes(location.hostname.toLowerCase());
    if (!siteEnabled) {
      Array.from(mediaButtons.keys()).forEach(removeButton);
    } else {
      schedulePositionUpdate();
    }
  }

  chrome.storage.local.get({ disabledSites: [] }, (settings) => {
    applyDisabledSites(settings.disabledSites);
  });
  chrome.storage.onChanged.addListener((changes, areaName) => {
    if (areaName !== "local" || !changes.disabledSites) return;
    applyDisabledSites(changes.disabledSites.newValue);
  });

  function isYouTubeHost(host) {
    const value = host.toLowerCase();
    return value === "youtube.com" ||
      value.endsWith(".youtube.com") ||
      value === "youtu.be" ||
      value.endsWith(".youtu.be") ||
      value === "youtube-nocookie.com" ||
      value.endsWith(".youtube-nocookie.com");
  }

  function isYouTubeMediaHost(host) {
    const value = host.toLowerCase();
    return isYouTubeHost(value) ||
      value === "googlevideo.com" ||
      value.endsWith(".googlevideo.com");
  }

  function normalizeYouTubeVideoUrl(rawUrl) {
    try {
      const url = new URL(rawUrl, location.href);
      if (url.protocol !== "http:" && url.protocol !== "https:") return null;
      const host = url.hostname.toLowerCase();
      if (!isYouTubeHost(host)) return null;

      if (host === "youtu.be" || host.endsWith(".youtu.be")) {
        const videoId = url.pathname.split("/").filter(Boolean)[0];
        return videoId ? `https://www.youtube.com/watch?v=${encodeURIComponent(videoId)}` : null;
      }

      const path = url.pathname;
      if (path === "/watch") {
        const videoId = url.searchParams.get("v");
        return videoId ? `https://www.youtube.com/watch?v=${encodeURIComponent(videoId)}` : null;
      }
      if (path.startsWith("/shorts/")) {
        const videoId = path.slice("/shorts/".length).split("/")[0];
        return videoId ? `https://www.youtube.com/shorts/${encodeURIComponent(videoId)}` : null;
      }
      if (path.startsWith("/live/")) {
        const videoId = path.slice("/live/".length).split("/")[0];
        return videoId ? `https://www.youtube.com/live/${encodeURIComponent(videoId)}` : null;
      }
      if (path.startsWith("/embed/")) {
        const videoId = path.slice("/embed/".length).split("/")[0];
        return videoId ? `https://www.youtube.com/watch?v=${encodeURIComponent(videoId)}` : null;
      }
      return null;
    } catch {
      return null;
    }
  }

  function sanitizeFilename(title) {
    const cleaned = (title || "")
      .replace(/\s*-\s*YouTube\s*$/i, "")
      .replace(/[<>:"/\\|?*\x00-\x1f]/g, "_")
      .replace(/\s+/g, " ")
      .trim()
      .replace(/[. ]+$/, "");
    if (!cleaned) return null;
    // Keep the name well below the Windows MAX_PATH limits; long titles are
    // otherwise rejected by the app or the filesystem.
    const maxLength = 160;
    const shortened = cleaned.length > maxLength ? cleaned.slice(0, maxLength).trim() : cleaned;
    return /\.mp4$/i.test(shortened) ? shortened : `${shortened}.mp4`;
  }

  function getYouTubeTitle(video) {
    const preview = video.closest("ytd-video-preview");
    if (preview) {
      return preview.querySelector("#video-title, [id='video-title']")?.textContent;
    }
    const reel = video.closest("ytd-reel-video-renderer");
    if (reel) {
      return reel.querySelector("h2, .ytShortsVideoTitleViewModelHost, yt-formatted-string#title")?.textContent ||
        document.title;
    }
    const miniplayer = video.closest("ytd-miniplayer");
    if (miniplayer) {
      return miniplayer.querySelector(".ytd-miniplayer #video-title, yt-formatted-string.title")?.textContent;
    }
    if (location.pathname.startsWith("/embed/")) {
      return document.querySelector(".ytp-title-link")?.textContent || document.title;
    }
    return document.querySelector(
      "ytd-watch-metadata h1 yt-formatted-string, #above-the-fold #title h1, #title h1"
    )?.textContent || document.title;
  }

  function getYouTubeSource(video) {
    if (!isYouTubeHost(location.hostname)) return null;

    const preview = video.closest("ytd-video-preview");
    if (preview) {
      const previewLink = preview.querySelector("a[href*='/watch'], a[href*='/shorts/'], a[href*='/live/']")?.href;
      const normalizedPreviewUrl = previewLink ? normalizeYouTubeVideoUrl(previewLink) : null;
      if (!normalizedPreviewUrl) return null;
      return {
        type: "video",
        sourceType: "ytdlp",
        url: normalizedPreviewUrl,
        suggestedName: sanitizeFilename(getYouTubeTitle(video))
      };
    }

    const miniplayer = video.closest("ytd-miniplayer");
    if (miniplayer) {
      const miniLink = miniplayer.querySelector("a[href*='/watch'], a[href*='/shorts/'], a[href*='/live/']")?.href;
      const normalizedMiniUrl = miniLink ? normalizeYouTubeVideoUrl(miniLink) : null;
      if (!normalizedMiniUrl) return null;
      return {
        type: "video",
        sourceType: "ytdlp",
        url: normalizedMiniUrl,
        suggestedName: sanitizeFilename(getYouTubeTitle(video))
      };
    }

    const normalizedPageUrl = normalizeYouTubeVideoUrl(location.href);
    if (!normalizedPageUrl) return null;

    return {
      type: "video",
      sourceType: "ytdlp",
      url: normalizedPageUrl,
      suggestedName: sanitizeFilename(getYouTubeTitle(video))
    };
  }

  function filenameFromUrl(value) {
    try {
      const name = new URL(value).pathname.split("/").pop();
      return name ? decodeURIComponent(name) : null;
    } catch {
      return null;
    }
  }

  function getMediaSource(video) {
    if (video.mediaKeys) return null;

    const ytSource = getYouTubeSource(video);
    if (ytSource) return ytSource;

    const source = video.currentSrc || video.src || video.querySelector("source[src]")?.src;
    if (!source) return null;

    try {
      const url = new URL(source, location.href);
      if (url.protocol !== "http:" && url.protocol !== "https:") return null;
      if (isYouTubeMediaHost(url.hostname)) return null;
      if (/\.(m3u8|mpd|m4s|ism|isml)$/i.test(url.pathname)) return null;
      return {
        type: "video",
        sourceType: "http",
        url: url.href,
        suggestedName: filenameFromUrl(url.href)
      };
    } catch {
      return null;
    }
  }

  function createButton(video) {
    const host = document.createElement("div");
    host.setAttribute("data-syntax-downloader-button", "");
    host.style.cssText = [
      "position:fixed",
      "z-index:2147483647",
      `width:${buttonWidth}px`,
      `height:${buttonHeight}px`,
      "pointer-events:none"
    ].join(";");

    const shadow = host.attachShadow({ mode: "closed" });
    shadow.innerHTML = `
      <style>
        button {
          box-sizing: border-box;
          width: ${buttonWidth}px;
          height: ${buttonHeight}px;
          border: 1px solid rgba(255,255,255,.35);
          border-radius: 7px;
          background: #5b43d6;
          color: white;
          cursor: pointer;
          font: 600 12px "Segoe UI", sans-serif;
          box-shadow: 0 2px 8px rgba(0,0,0,.35);
          pointer-events: auto;
        }
        button:hover { background: #4932bf; }
        button:disabled { cursor: wait; opacity: .8; }
      </style>
      <button type="button" title="Send this video to Syntax-Downloader">Download</button>
    `;

    const button = shadow.querySelector("button");
    button.addEventListener("click", (event) => {
      event.preventDefault();
      event.stopPropagation();

      const url = host.downloadUrl;
      if (!url) return;
      button.disabled = true;
      button.textContent = "Sending...";

      try {
        chrome.runtime.sendMessage({
          type: messageType,
          mediaType: host.mediaType,
          sourceType: host.sourceType || "http",
          url,
          pageUrl: location.href,
          suggestedName: host.suggestedName || null
        }, (response) => {
          const error = chrome.runtime.lastError;
          if (error || !response?.ok) {
            button.disabled = false;
            button.textContent = "Try again";
            button.title = error?.message || response?.error || "Could not send this media to the app.";
            return;
          }

          button.textContent = "Sent";
          button.title = "Video added to Syntax-Downloader";
          window.setTimeout(() => {
            button.disabled = false;
            button.textContent = "Download";
          }, 1800);
        });
      } catch (error) {
        // The extension was reloaded or the message channel is gone.
        button.disabled = false;
        button.textContent = "Try again";
        button.title = String(error?.message || error);
      }
    });

    host.downloadButton = button;
    document.documentElement.appendChild(host);
    mediaButtons.set(video, host);
    return host;
  }

  function removeButton(media) {
    mediaButtons.get(media)?.remove();
    mediaButtons.delete(media);
  }

  function positionButton(video, host) {
    const rect = video.getBoundingClientRect();
    const minWidth = 120;
    const minHeight = 60;
    const visible = rect.width >= minWidth &&
      rect.height >= minHeight &&
      rect.bottom > 0 &&
      rect.top < window.innerHeight &&
      rect.right > 0 &&
      rect.left < window.innerWidth;

    if (!visible) return false;

    const fullscreenElement = document.fullscreenElement;
    if (fullscreenElement && (fullscreenElement === video || fullscreenElement.contains(video))) {
      if (host.parentElement !== fullscreenElement) {
        fullscreenElement.appendChild(host);
      }
      host.style.position = "absolute";
      host.style.left = "auto";
      host.style.right = "10px";
      host.style.top = "10px";
      host.style.display = "block";
      return true;
    }

    if (host.parentElement !== document.documentElement) {
      document.documentElement.appendChild(host);
    }
    host.style.position = "fixed";
    host.style.right = "auto";
    host.style.display = "block";
    host.style.left = `${Math.max(4, Math.min(rect.right - buttonWidth - 10, window.innerWidth - buttonWidth - 4))}px`;
    host.style.top = `${Math.max(4, Math.min(rect.top + 10, window.innerHeight - buttonHeight - 4))}px`;
    return true;
  }

  function updateMedia(video) {
    if (!visibleMedia.has(video)) return;
    if (!siteEnabled) {
      removeButton(video);
      return;
    }

    const source = getMediaSource(video);
    if (!source) {
      removeButton(video);
      return;
    }

    let host = mediaButtons.get(video);
    if (!host) host = createButton(video);
    host.mediaType = source.type;
    host.sourceType = source.sourceType;
    host.downloadUrl = source.url;
    host.suggestedName = source.suggestedName;
    host.downloadButton.title = source.sourceType === "ytdlp"
      ? "Download this YouTube video with Syntax-Downloader"
      : "Send this direct video URL to Syntax-Downloader";

    if (!positionButton(video, host)) removeButton(video);
  }

  function relatedVideo(element) {
    if (!(element instanceof Element)) return null;
    if (element instanceof HTMLVideoElement) return element;
    return element.closest("video");
  }

  function observeMedia(video) {
    if (observedMedia.has(video)) return;
    observedMedia.add(video);
    intersectionObserver.observe(video);

    ["loadedmetadata", "emptied", "play"].forEach((eventName) => {
      video.addEventListener(eventName, () => updateMedia(video));
    });
  }

  function cleanupMedia(media) {
    intersectionObserver.unobserve(media);
    observedMedia.delete(media);
    visibleMedia.delete(media);
    removeButton(media);
  }

  function visitVideos(node, visitor) {
    if (!(node instanceof Element)) return;
    if (node instanceof HTMLVideoElement) visitor(node);
    node.querySelectorAll("video").forEach(visitor);
  }

  function schedulePositionUpdate() {
    if (animationFrame) return;
    animationFrame = window.requestAnimationFrame(() => {
      animationFrame = 0;
      document.querySelectorAll("video").forEach(observeMedia);
      visibleMedia.forEach(updateMedia);
    });
  }

  const intersectionObserver = new IntersectionObserver((entries) => {
    entries.forEach((entry) => {
      if (entry.isIntersecting) {
        visibleMedia.add(entry.target);
        updateMedia(entry.target);
      } else {
        visibleMedia.delete(entry.target);
        removeButton(entry.target);
      }
    });
  });

  const mutationObserver = new MutationObserver((records) => {
    const changedMedia = new Set();

    records.forEach((record) => {
      if (record.type === "attributes") {
        const video = relatedVideo(record.target);
        if (video) {
          observeMedia(video);
          changedMedia.add(video);
        }
        return;
      }

      const targetVideo = relatedVideo(record.target);
      if (targetVideo) {
        observeMedia(targetVideo);
        changedMedia.add(targetVideo);
      }
      record.addedNodes.forEach((node) => {
        visitVideos(node, (video) => {
          observeMedia(video);
          changedMedia.add(video);
        });
        const video = relatedVideo(node);
        if (video) {
          observeMedia(video);
          changedMedia.add(video);
        }
      });
      record.removedNodes.forEach((node) => visitVideos(node, cleanupMedia));
    });

    changedMedia.forEach(updateMedia);
  });

  document.querySelectorAll("video").forEach(observeMedia);
  mutationObserver.observe(document.documentElement, {
    childList: true,
    subtree: true,
    attributes: true,
    attributeFilter: ["src"]
  });
  window.addEventListener("scroll", schedulePositionUpdate, { passive: true, capture: true });
  window.addEventListener("resize", schedulePositionUpdate, { passive: true });
  window.addEventListener("popstate", schedulePositionUpdate);
  window.addEventListener("yt-navigate-finish", schedulePositionUpdate);
  window.addEventListener("yt-page-data-updated", schedulePositionUpdate);
  document.addEventListener("fullscreenchange", schedulePositionUpdate);
})();
