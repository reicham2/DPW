#include "utils/camp_website.hpp"
#include <cctype>
#include <regex>

namespace
{
    std::string escape_html(const std::string &text)
    {
        std::string out;
        for (char c : text)
        {
            switch (c)
            {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
            }
        }
        return out;
    }

    // Older plain-text blocks: **fett**, *kursiv* and line breaks, like the frontend.
    std::string plain_text_html(const std::string &text)
    {
        static const std::regex bold(R"(\*\*(\S(?:[^*]*?\S)?)\*\*)");
        static const std::regex italic(R"(\*(\S(?:[^*\n]*?\S)?)\*)");
        std::string out = std::regex_replace(escape_html(text), bold, "<strong>$1</strong>");
        out = std::regex_replace(out, italic, "<em>$1</em>");
        return std::regex_replace(out, std::regex("\n"), "<br>");
    }

    std::string gallery_html(const nlohmann::json &ids, const std::map<std::string, CampWpMediaRef> &media)
    {
        std::string images;
        for (const auto &id : ids)
        {
            if (!id.is_string())
                continue;
            auto it = media.find(id.get<std::string>());
            if (it == media.end())
                continue;
            const auto &m = it->second;
            const std::string url = escape_html(m.url);
            images += "<!-- wp:image {\"id\":" + m.id + ",\"sizeSlug\":\"large\",\"linkDestination\":\"media\"} -->\n"
                      "<figure class=\"wp-block-image size-large\"><a href=\"" + url + "\"><img src=\"" + url +
                      "\" alt=\"\" class=\"wp-image-" + m.id + "\"/></a></figure>\n<!-- /wp:image -->\n";
        }
        if (images.empty())
            return "";
        return "<!-- wp:gallery {\"linkTo\":\"media\"} -->\n"
               "<figure class=\"wp-block-gallery has-nested-images columns-default is-cropped\">\n" +
               images + "</figure>\n<!-- /wp:gallery -->\n";
    }
}

std::string sanitize_camp_post_html(const std::string &html)
{
    static const std::regex tag_re(R"(^<(/?)([a-zA-Z][a-zA-Z0-9]*)\b([^<>]*)>)");
    static const std::regex href_re(R"re(\bhref\s*=\s*("([^"]*)"|'([^']*)'|([^\s>]+)))re", std::regex::icase);
    static const std::regex scheme_re(R"(^(https?:|mailto:))", std::regex::icase);
    static const char *allowed[] = {"p", "div", "br", "b", "strong", "i", "em", "u", "h3", "blockquote", "ul", "ol", "li", "a"};
    static const char *dropped[] = {"script", "style", "iframe", "object", "embed", "template", "svg", "math", "noscript", "textarea", "select"};
    std::string out;
    size_t i = 0;
    while (i < html.size())
    {
        if (html[i] != '<')
        {
            out += html[i++];
            continue;
        }
        if (html.compare(i, 4, "<!--") == 0)
        {
            const size_t end = html.find("-->", i + 4);
            i = end == std::string::npos ? html.size() : end + 3;
            continue;
        }
        std::smatch m;
        const std::string rest = html.substr(i, 2000);
        if (!std::regex_search(rest, m, tag_re))
        {
            out += "&lt;";
            ++i;
            continue;
        }
        i += m.length(0);
        std::string name = m[2].str();
        for (auto &c : name)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const bool closing = !m[1].str().empty();
        bool drop_content = false;
        for (const char *d : dropped)
            drop_content = drop_content || name == d;
        if (drop_content && !closing)
        {
            const size_t end = html.find("</", i);
            size_t pos = end;
            // Skip to the matching closing tag (case-insensitive).
            while (pos != std::string::npos)
            {
                std::string candidate = html.substr(pos + 2, name.size());
                for (auto &c : candidate)
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (candidate == name)
                    break;
                pos = html.find("</", pos + 2);
            }
            if (pos == std::string::npos)
                return out;
            const size_t close = html.find('>', pos);
            i = close == std::string::npos ? html.size() : close + 1;
            continue;
        }
        bool ok = false;
        for (const char *a : allowed)
            ok = ok || name == a;
        if (!ok)
            continue;
        if (closing)
        {
            if (name != "br")
                out += "</" + name + ">";
            continue;
        }
        if (name == "a")
        {
            std::smatch h;
            const std::string attrs = m[3].str();
            std::string href;
            if (std::regex_search(attrs, h, href_re))
                href = h[2].matched ? h[2].str() : h[3].matched ? h[3].str() : h[4].str();
            if (!href.empty() && std::regex_search(href, scheme_re))
                out += "<a href=\"" + escape_html(href) + "\">";
            else
                out += "<a>";
            continue;
        }
        out += "<" + name + ">";
    }
    return out;
}

std::string camp_post_wp_html(const nlohmann::json &blocks, const std::map<std::string, CampWpMediaRef> &media)
{
    std::string out;
    if (!blocks.is_array())
        return out;
    for (const auto &b : blocks)
    {
        const std::string type = b.value("type", "");
        if (type == "text")
            out += sanitize_camp_post_html(b.value("html", "")) + "\n";
        else if (type == "paragraph")
            out += "<p>" + plain_text_html(b.value("text", "")) + "</p>\n";
        else if (type == "heading")
            out += "<h3>" + escape_html(b.value("text", "")) + "</h3>\n";
        else if (type == "quote")
            out += "<blockquote>" + plain_text_html(b.value("text", "")) + "</blockquote>\n";
        else if (type == "list" && b.contains("items") && b["items"].is_array())
        {
            out += "<ul>";
            for (const auto &item : b["items"])
                if (item.is_string())
                    out += "<li>" + plain_text_html(item.get<std::string>()) + "</li>";
            out += "</ul>\n";
        }
        else if (type == "images")
            out += gallery_html(b.value("image_ids", nlohmann::json::array()), media);
    }
    return out;
}
