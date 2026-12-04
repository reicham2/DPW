#include "utils/activity_helpers.hpp"
#include "infra/app_config.hpp"
#include "db/database.hpp"
#include "utils/strings.hpp"
#include "json.hpp"
#include <unordered_set>
#include <cstdlib>
#include <regex>

std::string activity_absolute_link(Database &db, const std::string &activity_id)
{
    std::string base = app_config::get_or(db, app_config::kPublicBaseUrl, "");
    base = trim_ascii(base);
    while (!base.empty() && base.back() == '/')
        base.pop_back();
    if (base.empty())
        throw std::runtime_error("Öffentliche Basis-URL ist nicht konfiguriert");
    return base + "/activities/" + activity_id;
}

std::string format_date_ddmmyyyy(const std::string &iso)
{
    if (iso.size() >= 10 && iso[4] == '-' && iso[7] == '-')
        return iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4);
    return iso;
}

namespace
{
    // Days since 1970-01-01 of a proleptic Gregorian date (H. Hinnant's days_from_civil).
    long days_from_civil(int y, int m, int d)
    {
        y -= m <= 2;
        const long era = (y >= 0 ? y : y - 399) / 400;
        const long yoe = y - era * 400;
        const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return era * 146097 + doe - 719468;
    }

    bool all_digits(const std::string &s, size_t pos, size_t len)
    {
        for (size_t i = pos; i < pos + len; ++i)
            if (s[i] < '0' || s[i] > '9')
                return false;
        return true;
    }

    // "HH:MM" (also "H:MM" and "HH:MM:SS") -> minutes after midnight; 24:00 is allowed.
    std::optional<int> minutes_of_day(const std::string &time)
    {
        size_t colon = time.find(':');
        if (colon == std::string::npos || colon == 0 || colon > 2 || time.size() < colon + 3 ||
            !all_digits(time, 0, colon) || !all_digits(time, colon + 1, 2))
            return std::nullopt;
        int h = std::stoi(time.substr(0, colon));
        int m = std::stoi(time.substr(colon + 1, 2));
        if (m > 59 || h > 24 || (h == 24 && m != 0))
            return std::nullopt;
        return h * 60 + m;
    }
}

std::optional<EventTimeWindow> eventon_time_window(const std::string &date,
                                                   const std::string &start_time,
                                                   const std::string &end_time)
{
    if (date.size() < 10 || date[4] != '-' || date[7] != '-' || !all_digits(date, 0, 4) ||
        !all_digits(date, 5, 2) || !all_digits(date, 8, 2))
        return std::nullopt;
    int y = std::stoi(date.substr(0, 4)), mo = std::stoi(date.substr(5, 2)), d = std::stoi(date.substr(8, 2));
    static const int month_days[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    if (mo < 1 || mo > 12 || d < 1 || d > month_days[mo - 1] || (mo == 2 && d == 29 && !leap))
        return std::nullopt;

    auto start = minutes_of_day(start_time);
    if (!start)
        return std::nullopt;
    int end = minutes_of_day(end_time).value_or(*start);
    if (end < *start)
        end += 24 * 60; // e.g. 19:00-02:00 ends the next morning

    long midnight = days_from_civil(y, mo, d) * 86400L;
    return EventTimeWindow{midnight + *start * 60L, midnight + end * 60L};
}

std::string join_display(const std::vector<std::string> &items)
{
    std::string out;
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (items[i].empty())
            continue;
        if (!out.empty())
            out += ", ";
        out += items[i];
    }
    if (out.empty())
        return "-";
    return out;
}

std::vector<std::string> unique_names_from_material(const std::vector<MaterialItem> &material)
{
    std::vector<std::string> out;
    std::unordered_set<std::string> seen;
    for (const auto &m : material)
    {
        for (const auto &name : m.responsible)
        {
            std::string t = trim_ascii(name);
            if (t.empty())
                continue;
            std::string key = to_lower_ascii(t);
            if (seen.insert(key).second)
                out.push_back(t);
        }
    }
    return out;
}

std::string normalize_assignee_key(const std::string &name)
{
    return to_lower_ascii(trim_ascii(name));
}

static const std::regex uuid_regex(
    "^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$",
    std::regex::icase | std::regex::optimize);

bool is_uuid_format(const std::string &s)
{
    return s.size() == 36 && std::regex_match(s, uuid_regex);
}

std::vector<std::string> resolve_ids_to_display_names(
    const std::vector<std::string> &entries,
    const std::vector<UserRecord> &all_users)
{
    std::vector<std::string> out;
    out.reserve(entries.size());
    for (const auto &entry : entries)
    {
        const std::string trimmed = trim_ascii(entry);
        if (is_uuid_format(trimmed))
        {
            bool found = false;
            for (const auto &u : all_users)
            {
                if (u.id == trimmed)
                {
                    out.push_back(u.display_name);
                    found = true;
                    break;
                }
            }
            if (!found)
                out.push_back(trimmed);
        }
        else
        {
            out.push_back(trimmed);
        }
    }
    return out;
}

bool user_matches_assignee(const UserRecord &user, const std::string &assignee)
{
    const std::string trimmed = trim_ascii(assignee);
    if (trimmed.empty())
        return false;

    if (trimmed == user.id)
        return true;

    const std::string assignee_key = to_lower_ascii(trimmed);
    if (assignee_key == normalize_assignee_key(user.display_name))
        return true;
    if (assignee_key == normalize_assignee_key(user.email))
        return true;

    const auto at = user.email.find('@');
    if (at != std::string::npos)
    {
        const std::string mail_local = user.email.substr(0, at);
        if (assignee_key == normalize_assignee_key(mail_local))
            return true;
    }

    return false;
}

bool user_in_assignee_list(const std::vector<std::string> &assignees, const UserRecord &user)
{
    for (const auto &assignee : assignees)
    {
        if (user_matches_assignee(user, assignee))
            return true;
    }
    return false;
}

bool contains_name_ci(const std::vector<std::string> &names, const std::string &needle)
{
    std::string key = to_lower_ascii(trim_ascii(needle));
    if (key.empty())
        return false;
    for (const auto &n : names)
    {
        if (to_lower_ascii(trim_ascii(n)) == key)
            return true;
    }
    return false;
}

std::vector<std::string> newly_assigned_users_from_material_delta(const std::vector<MaterialItem> &old_material,
                                                                   const std::vector<MaterialItem> &new_material)
{
    std::unordered_set<std::string> old_pairs;
    for (const auto &m : old_material)
    {
        const std::string material_key = to_lower_ascii(trim_ascii(m.name));
        if (material_key.empty())
            continue;
        for (const auto &name : m.responsible)
        {
            const std::string assignee_key = normalize_assignee_key(name);
            if (assignee_key.empty())
                continue;
            old_pairs.insert(material_key + "\n" + assignee_key);
        }
    }

    std::vector<std::string> out;
    std::unordered_set<std::string> seen_assignees;
    for (const auto &m : new_material)
    {
        const std::string material_key = to_lower_ascii(trim_ascii(m.name));
        if (material_key.empty())
            continue;
        for (const auto &name : m.responsible)
        {
            const std::string trimmed_name = trim_ascii(name);
            const std::string assignee_key = normalize_assignee_key(trimmed_name);
            if (assignee_key.empty())
                continue;

            const std::string pair_key = material_key + "\n" + assignee_key;
            if (old_pairs.find(pair_key) != old_pairs.end())
                continue;

            if (seen_assignees.insert(assignee_key).second)
                out.push_back(trimmed_name);
        }
    }
    return out;
}

nlohmann::json notification_to_json(const NotificationRecord &n)
{
    nlohmann::json j = {
        {"id", n.id},
        {"user_id", n.user_id},
        {"category", n.category},
        {"title", n.title},
        {"message", n.message},
        {"payload", n.payload},
        {"is_read", n.is_read},
        {"created_at", n.created_at},
    };
    j["link"] = n.link ? nlohmann::json(*n.link) : nlohmann::json(nullptr);
    return j;
}
