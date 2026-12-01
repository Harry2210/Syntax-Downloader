#pragma once

#include <string>
#include <vector>

namespace sdl::engine {

struct GrabbedLink {
    std::string url;
    std::string filename;
    std::string category;
    bool is_stream = false;
};

// Expands numeric wildcard ranges such as https://example.com/file_[01..10].zip
std::vector<std::string> expand_batch_url_pattern(const std::string& pattern, size_t max_urls = 500);

// Parses multi-line URLs (expanding any [a..b] patterns), keeping unique valid http(s) URLs.
std::vector<std::string> parse_batch_urls(const std::string& multiline_text, size_t max_urls = 500);

// Extracts unique http(s) links from HTML content using a base URL.
std::vector<GrabbedLink> extract_links_from_html(const std::string& html, const std::string& base_url);

// Fetches a webpage via Winsock2/SChannel and extracts downloadable links.
bool grab_site_links(const std::string& page_url, std::vector<GrabbedLink>& links_out, std::string& err_out);

} // namespace sdl::engine
