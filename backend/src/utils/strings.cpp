#include "utils/strings.hpp"
#include <ctime>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>

std::string to_lower_ascii(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trim_ascii(std::string s)
{
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char c)
                                    { return !std::isspace(c); }));
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char c)
                         { return !std::isspace(c); })
                .base(),
            s.end());
    return s;
}

// ── HTTP status text ────────────────────────────────────────────────────────

const char *status_text(int code)
{
    switch (code)
    {
    case 200:
        return "200 OK";
    case 201:
        return "201 Created";
    case 204:
        return "204 No Content";
    case 400:
        return "400 Bad Request";
    case 401:
        return "401 Unauthorized";
    case 403:
        return "403 Forbidden";
    case 404:
        return "404 Not Found";
    case 409:
        return "409 Conflict";
    case 413:
        return "413 Payload Too Large";
    case 429:
        return "429 Too Many Requests";
    case 502:
        return "502 Bad Gateway";
    case 503:
        return "503 Service Unavailable";
    case 500:
        return "500 Internal Server Error";
    default:
        return "200 OK";
    }
}

// ── URL decoding ────────────────────────────────────────────────────────────

std::string url_decode(const std::string &src)
{
    std::string out;
    out.reserve(src.size());
    for (size_t i = 0; i < src.size(); ++i)
    {
        if (src[i] == '%' && i + 2 < src.size())
        {
            unsigned int ch = 0;
            if (sscanf(src.c_str() + i + 1, "%2x", &ch) == 1)
            {
                out += static_cast<char>(ch);
                i += 2;
                continue;
            }
        }
        out += (src[i] == '+') ? ' ' : src[i];
    }
    return out;
}

// ── Date formatting (German) ────────────────────────────────────────────────

namespace
{
    std::optional<std::chrono::year_month_day> parse_iso_date(const std::string &iso)
    {
        if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-')
            return std::nullopt;
        for (size_t i = 0; i < iso.size(); ++i)
            if (i != 4 && i != 7 && (iso[i] < '0' || iso[i] > '9'))
                return std::nullopt;
        const int y = std::stoi(iso.substr(0, 4));
        const auto date = std::chrono::year{y} /
            std::chrono::month{static_cast<unsigned>(std::stoi(iso.substr(5, 2)))} /
            std::chrono::day{static_cast<unsigned>(std::stoi(iso.substr(8, 2)))};
        if (y < 1 || !date.ok())
            return std::nullopt;
        return date;
    }
}

std::string format_date_long_de(const std::string &iso_date)
{
    const auto date = parse_iso_date(iso_date);
    if (!date)
        return iso_date;
    static const char *wdays[] = {"Sonntag", "Montag", "Dienstag", "Mittwoch",
                                  "Donnerstag", "Freitag", "Samstag"};
    static const char *months[] = {"Januar", "Februar", "März", "April", "Mai",
                                   "Juni", "Juli", "August", "September",
                                   "Oktober", "November", "Dezember"};
    std::string r = wdays[std::chrono::weekday{std::chrono::sys_days{*date}}.c_encoding()];
    r += ", ";
    r += std::to_string(static_cast<unsigned>(date->day()));
    r += ". ";
    r += months[static_cast<unsigned>(date->month()) - 1];
    r += " ";
    r += iso_date.substr(0, 4);
    return r;
}

std::optional<std::string> shift_iso_date(const std::string &iso_date, int days)
{
    using namespace std::chrono;
    const auto date = parse_iso_date(iso_date);
    if (!date)
        return std::nullopt;
    const sys_days start{*date};
    const sys_days first{year{1} / January / 1};
    const sys_days last{year{9999} / December / 31};
    if (days < (first - start).count() || days > (last - start).count())
        return std::nullopt;
    const year_month_day shifted{start + std::chrono::days{days}};
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02u-%02u",
                  static_cast<int>(shifted.year()),
                  static_cast<unsigned>(shifted.month()),
                  static_cast<unsigned>(shifted.day()));
    return std::string(buf);
}

std::string format_date_short_de(const std::string &iso_date)
{
    if (iso_date.size() < 10)
        return iso_date;
    return iso_date.substr(8, 2) + "." + iso_date.substr(5, 2) + "." + iso_date.substr(0, 4);
}

std::string sanitize_for_log(std::string_view text, size_t max_bytes)
{
    std::string out;
    out.reserve(std::min(text.size(), max_bytes) + 4);
    for (unsigned char c : text)
    {
        if (out.size() >= max_bytes)
        {
            // Do not leave a partial UTF-8 sequence before the marker.
            while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80)
                out.pop_back();
            if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0x80))
                out.pop_back();
            out += "...";
            return out;
        }
        if (c < 0x20 || c == 0x7F)
        {
            char escaped[5];
            std::snprintf(escaped, sizeof escaped, "\\x%02x", c);
            out += escaped;
        }
        else
        {
            out += static_cast<char>(c);
        }
    }
    return out;
}
