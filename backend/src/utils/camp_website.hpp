#pragma once
#include "json.hpp"
#include <map>
#include <string>

// Builds the WordPress content of a Lagerdraht (see infra/camp_website_sync.cpp).
// Pure function, unit-tested in tests/test_camps.cpp.

struct CampWpMediaRef
{
    std::string id;  // WordPress attachment ID
    std::string url; // public image URL
};

// Rich text blocks are passed through (the editor only produces simple tags),
// older plain-text blocks are escaped, galleries become WordPress gallery blocks.
// Images without a media entry are left out.
std::string camp_post_wp_html(const nlohmann::json &blocks, const std::map<std::string, CampWpMediaRef> &media);

// Keeps only the tags of the Lagerdraht editor (p, div, br, b, strong, i, em, u,
// h3, blockquote, ul, ol, li, a with http(s)/mailto href) without attributes;
// drops script/style content and comments. Text is passed through.
std::string sanitize_camp_post_html(const std::string &html);
