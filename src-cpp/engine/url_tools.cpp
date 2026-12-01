#include "engine/url_tools.hpp"
#include "core/utf8.hpp"
#include "engine/download_types.hpp"
#include "engine/http_socket.hpp"
#include "engine/media_downloader.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace sdl::engine {

std::vector<std::string> expand_batch_url_pattern(const std::string& raw, size_t max_urls) {
    std::string pat = trim_ascii(raw);
    if (pat.empty()) return {};

    size_t lb = pat.find('[');
    size_t rb = (lb == std::string::npos) ? std::string::npos : pat.find(']', lb + 1);
    if (lb != std::string::npos && rb != std::string::npos) {
        std::string inside = pat.substr(lb + 1, rb - lb - 1);
        size_t dots = inside.find("..");
        if (dots != std::string::npos) {
            std::string left = trim_ascii(inside.substr(0, dots));
            std::string right = trim_ascii(inside.substr(dots + 2));
            bool left_digits = !left.empty() && std::all_of(left.begin(), left.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
            bool right_digits = !right.empty() && std::all_of(right.begin(), right.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
            if (left_digits && right_digits) {
                long long a = std::strtoll(left.c_str(), nullptr, 10);
                long long b = std::strtoll(right.c_str(), nullptr, 10);
                int width = static_cast<int>(std::max(left.size(), right.size()));
                bool zero_pad = (left.size() > 1 && left[0] == '0') || (right.size() > 1 && right[0] == '0');
                int step = (a <= b) ? 1 : -1;
                std::string prefix = pat.substr(0, lb);
                std::string suffix = pat.substr(rb + 1);

                std::vector<std::string> out;
                for (long long cur = a; ; cur += step) {
                    if (out.size() >= max_urls) break;
                    char num_buf[32];
                    if (zero_pad) {
                        std::snprintf(num_buf, sizeof(num_buf), "%0*lld", width, cur);
                    } else {
                        std::snprintf(num_buf, sizeof(num_buf), "%lld", cur);
                    }
                    std::string candidate = prefix + num_buf + suffix;
                    if (parse_url(candidate)) {
                        out.push_back(std::move(candidate));
                    }
                    if (cur == b) break;
                }
                return out;
            }
        }
    }

    if (parse_url(pat)) return {pat};
    return {};
}

std::vector<std::string> parse_batch_urls(const std::string& multiline_text, size_t max_urls) {
    std::vector<std::string> out;
    std::set<std::string> seen;

    size_t pos = 0;
    while (pos < multiline_text.size() && out.size() < max_urls) {
        size_t nl = multiline_text.find_first_of("\r\n", pos);
        std::string line = trim_ascii(
            nl == std::string::npos ? multiline_text.substr(pos) : multiline_text.substr(pos, nl - pos));
        pos = (nl == std::string::npos) ? multiline_text.size() : (nl + 1);
        if (line.empty() || line[0] == '#') continue;

        auto expanded = expand_batch_url_pattern(line, max_urls - out.size());
        for (auto& u : expanded) {
            if (seen.insert(u).second) {
                out.push_back(std::move(u));
                if (out.size() >= max_urls) break;
            }
        }
    }
    return out;
}

std::vector<GrabbedLink> extract_links_from_html(const std::string& html, const std::string& base_url) {
    std::vector<GrabbedLink> out;
    auto base_parsed = parse_url(base_url);
    if (!base_parsed) return out;

    std::string lower = to_lower_ascii(html);
    std::set<std::string> seen;

    auto extract_attr = [&](const std::string& attr_name, bool media_tag) {
        std::string needle = attr_name + "=";
        size_t pos = 0;
        while (pos < lower.size() && out.size() < 500) {
            size_t hit = lower.find(needle, pos);
            if (hit == std::string::npos) break;
            if (hit > 0 && std::isalnum(static_cast<unsigned char>(lower[hit - 1]))) {
                pos = hit + needle.size();
                continue;
            }
            size_t val_start = hit + needle.size();
            while (val_start < html.size() && (html[val_start] == ' ' || html[val_start] == '\t')) {
                ++val_start;
            }
            if (val_start >= html.size()) break;

            std::string raw_val;
            char q = html[val_start];
            if (q == '"' || q == '\'') {
                size_t end_q = html.find(q, val_start + 1);
                if (end_q == std::string::npos) break;
                raw_val = html.substr(val_start + 1, end_q - val_start - 1);
                pos = end_q + 1;
            } else {
                size_t end_ws = html.find_first_of(" \t\r\n>", val_start);
                if (end_ws == std::string::npos) end_ws = html.size();
                raw_val = html.substr(val_start, end_ws - val_start);
                pos = end_ws;
            }

            raw_val = trim_ascii(raw_val);
            if (raw_val.empty() || raw_val[0] == '#') continue;
            std::string val_lower = to_lower_ascii(raw_val);
            if (val_lower.rfind("javascript:", 0) == 0 || val_lower.rfind("mailto:", 0) == 0 ||
                val_lower.rfind("data:", 0) == 0 || val_lower.rfind("blob:", 0) == 0) {
                continue;
            }

            std::string resolved = resolve_redirect_url(*base_parsed, raw_val);
            auto parsed = parse_url(resolved);
            if (!parsed) continue;
            if (resolved == base_url) continue;
            if (!seen.insert(resolved).second) continue;

            std::string fn = sanitize_filename(url_filename_from_url(resolved));
            std::string cat = category_for(fn);
            bool stream = media_tag || requires_media_extractor(*parsed, false);
            if (stream && cat == "Other") cat = "Videos";

            out.push_back(GrabbedLink{resolved, fn, cat, stream});
        }
    };

    extract_attr("href", false);
    extract_attr("src", true);
    return out;
}

bool grab_site_links(const std::string& page_url, std::vector<GrabbedLink>& links_out, std::string& err_out) {
    links_out.clear();
    if (!parse_url(page_url)) {
        err_out = "Please enter a valid http:// or https:// URL";
        return false;
    }

    HttpRequest req;
    req.method = "GET";
    req.url = page_url;
    req.connect_timeout_ms = 10000;
    req.read_timeout_ms = 20000;
    req.headers.emplace_back("Accept", "text/html,application/xhtml+xml,*/*");

    std::string body;
    HttpResult hr = http_execute(req, nullptr, nullptr, nullptr, &body);
    if (!hr.ok) {
        err_out = hr.error.empty() ? "Failed to fetch page" : hr.error;
        return false;
    }
    if (!hr.response.is_success()) {
        err_out = "Server returned HTTP " + std::to_string(hr.response.status_code);
        return false;
    }
    std::string final_url = hr.response.final_url.empty() ? page_url : hr.response.final_url;
    links_out = extract_links_from_html(body, final_url);
    return true;
}

} // namespace sdl::engine
