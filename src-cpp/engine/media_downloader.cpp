#define NOMINMAX
#include "engine/media_downloader.hpp"
#include "core/utf8.hpp"
#include "engine/download_engine.hpp"
#include "win32/win32_file.hpp"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <queue>
#include <thread>

namespace sdl::engine {

bool requires_media_extractor(const ParsedUrl& url, bool requested) {
    if (requested) return true;
    std::string host = to_lower_ascii(url.host);
    static const char* kSites[] = {
        "youtube.com", "youtu.be", "vimeo.com", "tiktok.com", "twitter.com",
        "x.com", "instagram.com", "facebook.com", "fb.watch", "reddit.com",
        "twitch.tv", "dailymotion.com", "rumble.com", "soundcloud.com", "bilibili.com"
    };
    for (const char* site : kSites) {
        std::string s(site);
        if (host == s) return true;
        std::string suffix = "." + s;
        if (host.size() > suffix.size() &&
            host.compare(host.size() - suffix.size(), suffix.size(), suffix) == 0) {
            return true;
        }
    }
    std::string path = to_lower_ascii(url.path_and_query);
    size_t q = path.find('?');
    if (q != std::string::npos) path.resize(q);
    auto ends_with = [&](const char* ext) {
        size_t len = std::strlen(ext);
        return path.size() >= len && path.compare(path.size() - len, len, ext) == 0;
    };
    return ends_with(".m3u8") || ends_with(".mpd");
}

std::optional<std::pair<uint64_t, uint64_t>> parse_media_progress(const std::string& line) {
    constexpr const char* kPrefix = "SDL_PROGRESS:";
    if (line.rfind(kPrefix, 0) != 0) return std::nullopt;
    std::string rest = line.substr(std::strlen(kPrefix));
    size_t p1 = rest.find('|');
    if (p1 == std::string::npos) return std::nullopt;
    size_t p2 = rest.find('|', p1 + 1);
    if (p2 == std::string::npos || rest.find('|', p2 + 1) != std::string::npos) return std::nullopt;

    std::string dl_str = trim_ascii(rest.substr(0, p1));
    std::string tot_str = trim_ascii(rest.substr(p1 + 1, p2 - p1 - 1));
    if (dl_str.empty()) return std::nullopt;
    char* end1 = nullptr;
    unsigned long long dl = std::strtoull(dl_str.c_str(), &end1, 10);
    if (end1 == dl_str.c_str() || *end1 != '\0') return std::nullopt;

    uint64_t total = 0;
    if (!tot_str.empty()) {
        char* end2 = nullptr;
        unsigned long long t = std::strtoull(tot_str.c_str(), &end2, 10);
        if (end2 != tot_str.c_str() && *end2 == '\0') total = static_cast<uint64_t>(t);
    }
    return std::make_pair(static_cast<uint64_t>(dl), total);
}

std::optional<uint64_t> plausible_media_total(uint64_t downloaded, uint64_t total) {
    if (total > 0 && total >= downloaded) return total;
    return std::nullopt;
}

std::string media_video_format(bool has_ffmpeg) {
    return has_ffmpeg ? "bestvideo*+bestaudio/best" : "b";
}

std::string media_output_filename(const std::string& requested, const std::wstring& output_path,
                                  bool audio_only, bool has_ffmpeg) {
    std::wstring req_w = utf8_to_wide(requested);
    std::wstring req_ext = win32::extension_wide(req_w);
    if (!req_ext.empty() && (audio_only || has_ffmpeg)) {
        return requested;
    }
    std::wstring out_ext = win32::extension_wide(output_path);
    if (out_ext.empty()) return requested;
    std::wstring stem = req_ext.empty() ? req_w : req_w.substr(0, req_w.size() - req_ext.size());
    return wide_to_utf8(stem + out_ext);
}

bool valid_media_executable(const std::wstring& path) {
    uint64_t sz = 0;
    if (!win32::get_file_size(path, sz) || sz < 1024ULL * 1024ULL) {
        return false;
    }
    win32::Win32File f;
    if (!f.open(path, win32::Win32File::OpenMode::ReadExisting, false)) return false;
    uint8_t dos[64]{};
    size_t got = 0;
    if (!f.read_seq(dos, sizeof(dos), got) || got < sizeof(dos)) return false;
    if (dos[0] != 'M' || dos[1] != 'Z') return false;
    uint32_t pe_off = static_cast<uint32_t>(dos[0x3C]) |
                      (static_cast<uint32_t>(dos[0x3D]) << 8) |
                      (static_cast<uint32_t>(dos[0x3E]) << 16) |
                      (static_cast<uint32_t>(dos[0x3F]) << 24);
    LARGE_INTEGER li{};
    li.QuadPart = static_cast<LONGLONG>(pe_off);
    if (!SetFilePointerEx(f.native_handle(), li, nullptr, FILE_BEGIN)) return false;
    uint8_t pe[4]{};
    if (!f.read_seq(pe, sizeof(pe), got) || got < 4) return false;
    return pe[0] == 'P' && pe[1] == 'E' && pe[2] == 0 && pe[3] == 0;
}

std::optional<std::wstring> find_media_executable(const std::wstring& name) {
    std::wstring exe = name + L".exe";
    std::wstring rel = win32::resolve_resource_path(win32::join_path(L"bin", exe));
    if (!rel.empty() && valid_media_executable(rel)) {
        return rel;
    }
    wchar_t found[MAX_PATH * 2]{};
    DWORD len = SearchPathW(nullptr, exe.c_str(), nullptr, MAX_PATH * 2, found, nullptr);
    if (len > 0 && len < MAX_PATH * 2) {
        std::wstring cand(found, len);
        if (valid_media_executable(cand)) return cand;
    }
    auto check_dir = [&](const std::wstring& dir) -> std::optional<std::wstring> {
        if (dir.empty()) return std::nullopt;
        std::wstring cand = win32::join_path(dir, exe);
        if (valid_media_executable(cand)) return cand;
        return std::nullopt;
    };
    wchar_t env[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", env, MAX_PATH) > 0) {
        if (auto p = check_dir(win32::join_path(env, L"Microsoft\\WinGet\\Links"))) return p;
    }
    if (GetEnvironmentVariableW(L"ProgramFiles", env, MAX_PATH) > 0) {
        if (auto p = check_dir(win32::join_path(env, L"ffmpeg\\bin"))) return p;
    }
    if (auto p = check_dir(L"C:\\ffmpeg\\bin")) return p;
    return std::nullopt;
}

bool remove_media_partials(const std::wstring& directory, const std::string& id, std::string* err) {
    std::vector<win32::DirEntry> entries;
    if (!win32::list_directory(directory, entries, err)) return false;
    std::wstring prefix = L"." + utf8_to_wide(id) + L".";
    for (const auto& entry : entries) {
        if (!entry.is_dir && entry.name.rfind(prefix, 0) == 0) {
            if (!win32::remove_file(win32::join_path(directory, entry.name), err)) return false;
        }
    }
    return true;
}

namespace {
std::wstring quote_arg(const std::wstring& arg) {
    if (arg.find_first_of(L" \t\"") == std::wstring::npos && !arg.empty()) return arg;
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
        } else if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
            backslashes = 0;
        } else {
            out.append(backslashes, L'\\');
            out.push_back(c);
            backslashes = 0;
        }
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

void update_media_partial_size(DownloadEngine& engine, const std::string& id, const std::wstring& directory) {
    std::vector<win32::DirEntry> entries;
    if (!win32::list_directory(directory, entries)) return;
    std::wstring prefix = L"." + utf8_to_wide(id) + L".";
    uint64_t total_part_bytes = 0;
    for (const auto& entry : entries) {
        if (entry.is_dir || entry.name.rfind(prefix, 0) != 0) continue;
        bool ends_part = entry.name.size() >= 5 && entry.name.compare(entry.name.size() - 5, 5, L".part") == 0;
        bool has_frag = entry.name.find(L".part-Frag") != std::wstring::npos;
        bool ends_ytdl = entry.name.size() >= 5 && entry.name.compare(entry.name.size() - 5, 5, L".ytdl") == 0;
        if (ends_part || has_frag || ends_ytdl) {
            total_part_bytes += entry.size;
        }
    }
    engine.mutate_download(id, [&](Download& cur) {
        cur.downloaded_size = total_part_bytes;
        cur.speed = 0;
        cur.resumable = true;
        if (cur.total_size > 0) {
            if (total_part_bytes > cur.total_size) {
                cur.total_size = 0;
                cur.progress = 0.0;
            } else {
                cur.progress = std::min(100.0, static_cast<double>(total_part_bytes) / static_cast<double>(cur.total_size) * 100.0);
            }
        }
    }, true);
}
} // namespace

bool probe_media_url(const std::string& url, MediaProbeResult& out) {
    out = MediaProbeResult{};
    auto yt_dlp = find_media_executable(L"yt-dlp");
    if (!yt_dlp) {
        out.error = "yt-dlp.exe is required to inspect media URLs.";
        return false;
    }
    auto deno = find_media_executable(L"deno");

    std::vector<std::wstring> args;
    args.push_back(*yt_dlp);
    args.push_back(L"--ignore-config");
    args.push_back(L"--no-colors");
    args.push_back(L"--dump-single-json");
    args.push_back(L"--flat-playlist");
    args.push_back(L"--socket-timeout"); args.push_back(L"12");
    if (deno) {
        args.push_back(L"--js-runtimes");
        args.push_back(L"deno:" + *deno);
    }
    ProxyConfig gp = get_global_proxy();
    if (gp.enabled()) {
        args.push_back(L"--proxy");
        args.push_back(utf8_to_wide(gp.to_url_string()));
    }
    args.push_back(L"--");
    args.push_back(utf8_to_wide(url));

    std::wstring cmdline;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) cmdline.push_back(L' ');
        cmdline += quote_arg(args[i]);
    }

    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE out_read = nullptr, out_write = nullptr;
    HANDLE err_read = nullptr, err_write = nullptr;
    if (!CreatePipe(&out_read, &out_write, &sa, 0) || !CreatePipe(&err_read, &err_write, &sa, 0)) {
        if (out_read) CloseHandle(out_read);
        if (out_write) CloseHandle(out_write);
        if (err_read) CloseHandle(err_read);
        if (err_write) CloseHandle(err_write);
        out.error = "Could not create pipes for yt-dlp probe";
        return false;
    }
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(err_read, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out_write;
    si.hStdError = err_write;
    si.hStdInput = INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(yt_dlp->c_str(), cmdline.data(), nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(out_read); CloseHandle(out_write);
        CloseHandle(err_read); CloseHandle(err_write);
        out.error = "Failed to launch yt-dlp probe";
        return false;
    }
    CloseHandle(out_write);
    CloseHandle(err_write);

    std::string stdout_buf, stderr_buf;
    std::thread t_out([&]() {
        char b[8192]; DWORD g = 0;
        while (ReadFile(out_read, b, sizeof(b), &g, nullptr) && g > 0) stdout_buf.append(b, g);
    });
    std::thread t_err([&]() {
        char b[4096]; DWORD g = 0;
        while (ReadFile(err_read, b, sizeof(b), &g, nullptr) && g > 0) stderr_buf.append(b, g);
    });
    WaitForSingleObject(pi.hProcess, 30000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    t_out.join();
    t_err.join();
    CloseHandle(out_read);
    CloseHandle(err_read);

    auto parsed = JsonValue::parse(trim_ascii(stdout_buf));
    if (!parsed || !parsed->is_object()) {
        std::string tail = trim_ascii(stderr_buf);
        out.error = tail.empty() ? ("yt-dlp probe failed (code " + std::to_string(code) + ")") : tail;
        return false;
    }

    out.ok = true;
    out.title = parsed->get("title").as_string("Media Download");
    if (parsed->get("entries").is_array() && !parsed->get("entries").as_array().empty()) {
        out.is_playlist = true;
        for (const auto& e : parsed->get("entries").as_array()) {
            MediaPlaylistItem item;
            item.title = e.get("title").as_string();
            item.url = e.get("webpage_url").as_string();
            if (item.url.empty()) item.url = e.get("url").as_string();
            if (item.url.empty() && e.get("id").is_string()) {
                item.url = "https://www.youtube.com/watch?v=" + e.get("id").as_string();
            }
            if (item.url.rfind("http", 0) != 0) continue;
            if (item.title.empty()) item.title = item.url;
            if (e.get("duration").is_number()) {
                int sec = static_cast<int>(e.get("duration").as_int(0));
                if (sec > 0) {
                    char buf[32];
                    std::snprintf(buf, sizeof(buf), "%d:%02d", sec / 60, sec % 60);
                    item.duration = buf;
                }
            }
            out.entries.push_back(std::move(item));
        }
    }

    out.formats = {
        {"best", "Best Quality Video (MP4)", false},
        {"4k", "Ultra HD 2160p / 4K (MP4)", false},
        {"1080p", "Full HD 1080p (MP4)", false},
        {"720p", "HD 720p (MP4)", false},
        {"480p", "SD 480p (MP4)", false},
        {"mp3_320", "Audio Only MP3 (320 kbps)", true},
        {"mp3_192", "Audio Only MP3 (192 kbps)", true},
        {"mp3_128", "Audio Only MP3 (128 kbps)", true},
        {"m4a", "Audio Only M4A (AAC)", true}
    };
    return true;
}

bool run_media_download(
    DownloadEngine& engine,
    const std::string& id,
    const std::atomic<uint8_t>& control,
    const Download& initial_download,
    const std::wstring& destination_dir,
    std::string& err_out) {
    engine.mutate_download(id, [](Download& cur) { cur.stage = "Preparing video"; }, true);

    auto media_started = std::chrono::steady_clock::now();
    uint64_t initial_media_bytes = initial_download.downloaded_size;

    auto yt_dlp = find_media_executable(L"yt-dlp");
    if (!yt_dlp) {
        err_out = "yt-dlp.exe is required for video downloads. Place yt-dlp.exe in bin\\ or on PATH.";
        return false;
    }
    auto deno = find_media_executable(L"deno");
    auto ffmpeg = find_media_executable(L"ffmpeg");

    std::wstring req_ext = win32::extension_wide(utf8_to_wide(initial_download.filename));
    std::string fmt_key = to_lower_ascii(trim_ascii(initial_download.media_format));
    bool ext_mp3 = iequals_ascii(wide_to_utf8(req_ext), ".mp3");
    bool ext_m4a = iequals_ascii(wide_to_utf8(req_ext), ".m4a");
    bool audio_mp3 = ext_mp3 || fmt_key.rfind("mp3", 0) == 0;
    bool audio_m4a = (!audio_mp3) && (ext_m4a || fmt_key == "m4a");
    bool audio_only = audio_mp3 || audio_m4a;
    if (audio_only && !ffmpeg) {
        err_out = "ffmpeg.exe is required to extract audio. Install a 64-bit FFmpeg build and add its folder to PATH.";
        return false;
    }

    std::wstring output_template = win32::join_path(destination_dir, L"." + utf8_to_wide(id) + L".%(ext)s");
    uint64_t frag_conns = std::clamp<uint64_t>(initial_download.max_segments, 1, 16);

    std::vector<std::wstring> args;
    args.push_back(*yt_dlp);
    args.push_back(L"--ignore-config");
    args.push_back(L"--newline");
    args.push_back(L"--no-playlist");
    args.push_back(L"--no-colors");
    args.push_back(L"--continue");
    args.push_back(L"--no-overwrites");
    args.push_back(L"--socket-timeout"); args.push_back(L"15");
    args.push_back(L"--retries"); args.push_back(L"3");
    args.push_back(L"--fragment-retries"); args.push_back(L"3");
    args.push_back(L"--concurrent-fragments"); args.push_back(std::to_wstring(frag_conns));
    args.push_back(L"--extractor-retries"); args.push_back(L"1");
    args.push_back(L"--file-access-retries"); args.push_back(L"2");
    args.push_back(L"--progress-template");
    args.push_back(L"download:SDL_PROGRESS:%(progress.downloaded_bytes)s|%(progress.total_bytes)s|%(progress.total_bytes_estimate)s");
    args.push_back(L"--print"); args.push_back(L"after_move:SDL_FILE:%(filepath)s");
    args.push_back(L"--print"); args.push_back(audio_only ? L"before_dl:SDL_STAGE:Downloading audio" : L"before_dl:SDL_STAGE:Downloading video");
    args.push_back(L"--no-quiet");
    args.push_back(L"--output"); args.push_back(output_template);

    if (ffmpeg) {
        args.push_back(L"--ffmpeg-location");
        args.push_back(*ffmpeg);
    }
    if (deno) {
        args.push_back(L"--js-runtimes");
        args.push_back(L"deno:" + *deno);
        args.push_back(L"--remote-components");
        args.push_back(L"ejs:github");
    }
    ProxyConfig gp = get_global_proxy();
    if (gp.enabled()) {
        args.push_back(L"--proxy");
        args.push_back(utf8_to_wide(gp.to_url_string()));
    }
    if (audio_only) {
        args.push_back(L"--format");
        args.push_back(L"bestaudio/best");
        args.push_back(L"--extract-audio");
        args.push_back(L"--audio-format");
        args.push_back(audio_m4a ? L"m4a" : L"mp3");
        std::wstring q = L"0";
        if (fmt_key == "mp3_320") q = L"320K";
        else if (fmt_key == "mp3_192") q = L"192K";
        else if (fmt_key == "mp3_128") q = L"128K";
        args.push_back(L"--audio-quality");
        args.push_back(q);
    } else if (ffmpeg) {
        std::wstring vfmt = utf8_to_wide(media_video_format(true));
        if (fmt_key == "4k") vfmt = L"bestvideo[height<=2160]+bestaudio/best[height<=2160]/best";
        else if (fmt_key == "1080p") vfmt = L"bestvideo[height<=1080]+bestaudio/best[height<=1080]/best";
        else if (fmt_key == "720p") vfmt = L"bestvideo[height<=720]+bestaudio/best[height<=720]/best";
        else if (fmt_key == "480p") vfmt = L"bestvideo[height<=480]+bestaudio/best[height<=480]/best";
        args.push_back(L"--format");
        args.push_back(vfmt);
        args.push_back(L"--merge-output-format");
        args.push_back(L"mp4");
    } else {
        args.push_back(L"--format");
        args.push_back(utf8_to_wide(media_video_format(false)));
    }
    if (initial_download.embed_thumbnail && ffmpeg) {
        args.push_back(L"--embed-thumbnail");
    }
    if (initial_download.write_subtitles) {
        args.push_back(L"--write-subs");
        args.push_back(L"--sub-langs");
        args.push_back(L"en.*");
    }
    if (!initial_download.referrer.empty()) {
        args.push_back(L"--add-header");
        args.push_back(L"Referer:" + utf8_to_wide(initial_download.referrer));
    }
    if (!initial_download.cookies.empty()) {
        args.push_back(L"--add-header");
        args.push_back(L"Cookie:" + utf8_to_wide(initial_download.cookies));
    }
    if (!initial_download.user_agent.empty()) {
        args.push_back(L"--user-agent");
        args.push_back(utf8_to_wide(initial_download.user_agent));
    }
    args.push_back(L"--");
    args.push_back(utf8_to_wide(initial_download.url));

    std::wstring cmdline;
    for (size_t i = 0; i < args.size(); ++i) {
        if (i > 0) cmdline.push_back(L' ');
        cmdline += quote_arg(args[i]);
    }

    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE out_read = nullptr, out_write = nullptr;
    HANDLE err_read = nullptr, err_write = nullptr;
    if (!CreatePipe(&out_read, &out_write, &sa, 0) || !CreatePipe(&err_read, &err_write, &sa, 0)) {
        if (out_read) CloseHandle(out_read);
        if (out_write) CloseHandle(out_write);
        if (err_read) CloseHandle(err_read);
        if (err_write) CloseHandle(err_write);
        err_out = "Could not create pipes for yt-dlp";
        return false;
    }
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(err_read, HANDLE_FLAG_INHERIT, 0);

    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = out_write;
    si.hStdError = err_write;
    si.hStdInput = INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION pi{};

    BOOL started = CreateProcessW(
        yt_dlp->c_str(), cmdline.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &si, &pi);
    CloseHandle(out_write);
    CloseHandle(err_write);

    if (!started) {
        DWORD code = GetLastError();
        CloseHandle(out_read);
        CloseHandle(err_read);
        if (job) CloseHandle(job);
        err_out = "Could not start yt-dlp: " + win32::format_win32_error(code);
        return false;
    }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    std::mutex q_mutex;
    std::queue<std::string> line_q;
    std::string stderr_tail;

    auto read_pipe_lines = [](HANDLE pipe, bool is_stderr, std::mutex& mtx,
                              std::queue<std::string>& q, std::string& err_tail) {
        std::string acc;
        char buf[4096];
        while (true) {
            DWORD got = 0;
            if (!ReadFile(pipe, buf, sizeof(buf), &got, nullptr) || got == 0) break;
            acc.append(buf, got);
            size_t start = 0;
            while (true) {
                size_t nl = acc.find('\n', start);
                if (nl == std::string::npos) break;
                std::string line = acc.substr(start, nl - start);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                start = nl + 1;
                std::lock_guard<std::mutex> lock(mtx);
                if (!is_stderr || line.rfind("SDL_PROGRESS:", 0) == 0) {
                    q.push(std::move(line));
                } else {
                    err_tail += line;
                    err_tail.push_back('\n');
                    if (err_tail.size() > 8192) {
                        err_tail.erase(0, err_tail.size() - 8192);
                    }
                }
            }
            if (start > 0) acc.erase(0, start);
        }
        if (!acc.empty()) {
            if (!acc.empty() && acc.back() == '\r') acc.pop_back();
            std::lock_guard<std::mutex> lock(mtx);
            if (!is_stderr || acc.rfind("SDL_PROGRESS:", 0) == 0) {
                q.push(std::move(acc));
            } else {
                err_tail += acc;
            }
        }
    };

    std::thread out_thread(read_pipe_lines, out_read, false, std::ref(q_mutex), std::ref(line_q), std::ref(stderr_tail));
    std::thread err_thread(read_pipe_lines, err_read, true, std::ref(q_mutex), std::ref(line_q), std::ref(stderr_tail));

    auto speed_meter = std::make_shared<SpeedMeter>(initial_download.downloaded_size);
    engine.register_speed_meter(id, speed_meter);
    auto last_emit = std::chrono::steady_clock::now() - std::chrono::milliseconds(kProgressEventIntervalMs);
    uint64_t last_persisted_bytes = initial_download.downloaded_size;
    std::wstring output_path;

    auto process_line = [&](const std::string& line) {
        if (line.rfind("SDL_STAGE:", 0) == 0) {
            std::string stage = line.substr(10);
            auto snap = engine.mutate_download(id, [&](Download& cur) { cur.stage = stage; }, true);
            if (snap) engine.notify_progress(*snap);
        } else if (auto prog = parse_media_progress(line)) {
            uint64_t dl = prog->first;
            uint64_t tot = prog->second;
            auto now = std::chrono::steady_clock::now();
            uint64_t speed = speed_meter->sample(dl);
            auto snap = engine.mutate_download(id, [&](Download& cur) {
                cur.downloaded_size = dl;
                cur.stage = audio_only ? "Downloading audio" : "Downloading video";
                if (auto pt = plausible_media_total(dl, tot)) {
                    cur.total_size = *pt;
                    cur.progress = std::min(100.0, static_cast<double>(dl) / static_cast<double>(*pt) * 100.0);
                } else if (cur.total_size > 0 && cur.total_size < dl) {
                    cur.total_size = 0;
                    cur.progress = 0.0;
                }
                cur.resumable = true;
                cur.speed = speed;
            }, false);
            bool completed = plausible_media_total(dl, tot).has_value() && dl >= tot;
            if (snap && (completed || std::chrono::duration_cast<std::chrono::milliseconds>(now - last_emit).count() >= kProgressEventIntervalMs)) {
                last_emit = now;
                engine.notify_progress(*snap);
                engine.notify_speed();
            }
            if (dl / (1024ULL * 1024ULL) > last_persisted_bytes / (1024ULL * 1024ULL)) {
                engine.persist_downloads();
                last_persisted_bytes = dl;
            }
        } else if (line.rfind("SDL_FILE:", 0) == 0) {
            output_path = utf8_to_wide(trim_ascii(line.substr(9)));
        }
    };

    DWORD exit_code = 1;
    bool stopped_by_user = false;
    while (true) {
        if (control.load(std::memory_order_seq_cst) != kControlRunning) {
            stopped_by_user = true;
            if (job) {
                TerminateJobObject(job, 1);
            } else {
                TerminateProcess(pi.hProcess, 1);
            }
            WaitForSingleObject(pi.hProcess, 3000);
            break;
        }
        {
            std::queue<std::string> batch;
            {
                std::lock_guard<std::mutex> lock(q_mutex);
                std::swap(batch, line_q);
            }
            while (!batch.empty()) {
                process_line(batch.front());
                batch.pop();
            }
        }
        DWORD wait = WaitForSingleObject(pi.hProcess, 100);
        if (wait == WAIT_OBJECT_0) {
            GetExitCodeProcess(pi.hProcess, &exit_code);
            break;
        }
    }

    CloseHandle(pi.hProcess);
    if (job) CloseHandle(job);
    out_thread.join();
    err_thread.join();
    CloseHandle(out_read);
    CloseHandle(err_read);

    {
        std::lock_guard<std::mutex> lock(q_mutex);
        while (!line_q.empty()) {
            process_line(line_q.front());
            line_q.pop();
        }
    }

    if (stopped_by_user || control.load(std::memory_order_seq_cst) != kControlRunning) {
        if (control.load(std::memory_order_seq_cst) == kControlCancel) {
            remove_media_partials(destination_dir, id);
            engine.mutate_download(id, [](Download& cur) {
                cur.downloaded_size = 0;
                cur.progress = 0.0;
                cur.speed = 0;
            }, true);
        } else {
            update_media_partial_size(engine, id, destination_dir);
        }
        return true;
    }

    if (exit_code != 0) {
        update_media_partial_size(engine, id, destination_dir);
        std::string details = trim_ascii(stderr_tail);
        if (details.empty()) {
            err_out = "yt-dlp could not download this video (exit code " + std::to_string(exit_code) + ").";
        } else {
            err_out = "yt-dlp could not download this video: " + details;
        }
        return false;
    }

    if (output_path.empty()) {
        err_out = "yt-dlp finished without reporting the output file";
        return false;
    }

    uint64_t total_size = 0;
    if (!win32::get_file_size(output_path, total_size, &err_out)) {
        err_out = "Could not locate yt-dlp output file: " + err_out;
        return false;
    }

    std::string final_filename = (audio_only && !ext_mp3 && !ext_m4a)
        ? media_output_filename(initial_download.filename, output_path, false, false)
        : media_output_filename(initial_download.filename, output_path, audio_only, ffmpeg.has_value());
    std::wstring final_path = win32::unique_destination(destination_dir, utf8_to_wide(final_filename));
    if (!win32::move_file_replace(output_path, final_path, &err_out)) {
        err_out = "Could not finalize video download: " + err_out;
        return false;
    }
    remove_media_partials(destination_dir, id);

    std::string saved_name = wide_to_utf8(win32::filename_wide(final_path));
    double elapsed = std::max(0.001, std::chrono::duration<double>(std::chrono::steady_clock::now() - media_started).count());
    uint64_t avg_speed = total_size >= initial_media_bytes
        ? static_cast<uint64_t>(static_cast<double>(total_size - initial_media_bytes) / elapsed)
        : 0;

    engine.mutate_download(id, [&](Download& cur) {
        cur.filename = saved_name;
        cur.category = category_for(saved_name);
        cur.total_size = total_size;
        cur.downloaded_size = total_size;
        cur.progress = 100.0;
        cur.speed = 0;
        cur.average_speed = avg_speed;
        cur.resumable = false;
        cur.stage = "Complete";
        cur.error.reset();
    }, true);
    return true;
}

} // namespace sdl::engine
