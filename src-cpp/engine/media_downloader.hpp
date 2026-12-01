#pragma once

#include "engine/download_types.hpp"
#include "engine/http_socket.hpp"

#include <atomic>
#include <functional>
#include <optional>
#include <string>

namespace sdl::engine {

class DownloadEngine;

struct MediaFormatOption {
    std::string id;
    std::string label;
    bool is_audio = false;
};

struct MediaPlaylistItem {
    std::string title;
    std::string url;
    std::string duration;
};

struct MediaProbeResult {
    bool ok = false;
    std::string title;
    bool is_playlist = false;
    std::vector<MediaPlaylistItem> entries;
    std::vector<MediaFormatOption> formats;
    std::string error;
};

bool requires_media_extractor(const ParsedUrl& url, bool requested);
std::optional<std::pair<uint64_t, uint64_t>> parse_media_progress(const std::string& line);
std::optional<uint64_t> plausible_media_total(uint64_t downloaded, uint64_t total);
std::string media_video_format(bool has_ffmpeg);
std::string media_output_filename(const std::string& requested, const std::wstring& output_path,
                                  bool audio_only, bool has_ffmpeg);
bool valid_media_executable(const std::wstring& path);
std::optional<std::wstring> find_media_executable(const std::wstring& name);
bool remove_media_partials(const std::wstring& directory, const std::string& id, std::string* err = nullptr);
bool probe_media_url(const std::string& url, MediaProbeResult& out);

bool run_media_download(
    DownloadEngine& engine,
    const std::string& id,
    const std::atomic<uint8_t>& control,
    const Download& initial_download,
    const std::wstring& destination_dir,
    std::string& err_out);

} // namespace sdl::engine
