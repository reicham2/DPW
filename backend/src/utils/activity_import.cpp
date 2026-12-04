#include "utils/activity_import.hpp"
#include "utils/strings.hpp"
#include "utils/templates.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>

namespace
{
    std::string normalize_spaces(const std::string &value)
    {
        std::string out;
        out.reserve(value.size());
        bool pending_space = false;
        for (unsigned char c : value)
        {
            if (std::isspace(c) || c < 0x20 || c == 0x7f)
            {
                pending_space = !out.empty();
                continue;
            }
            if (pending_space)
                out.push_back(' ');
            pending_space = false;
            out.push_back(static_cast<char>(c));
        }
        return out;
    }

    bool string_field(const nlohmann::json &obj, const char *key, std::string &out)
    {
        if (!obj.contains(key))
        {
            out.clear();
            return true;
        }
        if (!obj[key].is_string())
            return false;
        out = obj[key].get<std::string>();
        return true;
    }

    bool known(const std::vector<std::string> &values, const std::string &value)
    {
        return std::find(values.begin(), values.end(), value) != values.end();
    }

    bool valid_code(const std::string &code)
    {
        if (code.empty() || code.size() > 20)
            return false;
        for (unsigned char c : code)
            if (std::isspace(c) || c == ',' || c == ';' || c < 0x20)
                return false;
        return true;
    }

    std::string html_escape(const std::string &value)
    {
        std::string out;
        out.reserve(value.size());
        for (char c : value)
        {
            switch (c)
            {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out.push_back(c);
            }
        }
        return out;
    }

    std::optional<std::string> escaped(const std::optional<std::string> &value)
    {
        return value ? std::optional<std::string>(html_escape(*value)) : std::nullopt;
    }

    int minutes_of(const std::string &hhmm);

    // Validates a list of activity types; `owner` names the Stufe in errors (empty for the defaults).
    bool parse_type_list(const nlohmann::json &list, const std::string &owner,
                         std::vector<ActivityImportType> &out, std::string &error)
    {
        const std::string suffix = owner.empty() ? "" : " (Stufe «" + owner + "»)";
        if (!list.is_array())
        {
            error = "Aktivitätstypen müssen eine Liste sein" + suffix;
            return false;
        }
        if (list.size() > kActivityImportMaxTypes)
        {
            error = "Es sind höchstens 50 Aktivitätstypen erlaubt" + suffix;
            return false;
        }
        for (const auto &entry : list)
        {
            ActivityImportType type;
            if (!entry.is_object() || !string_field(entry, "name", type.name) ||
                !string_field(entry, "pattern", type.pattern) ||
                !string_field(entry, "start_time", type.start_time) ||
                !string_field(entry, "end_time", type.end_time) ||
                (entry.contains("enabled") && !entry["enabled"].is_boolean()))
            {
                error = "Ungültiger Aktivitätstyp" + suffix;
                return false;
            }
            type.name = normalize_spaces(type.name);
            type.pattern = normalize_spaces(type.pattern);
            type.enabled = entry.value("enabled", true);
            if (type.name.empty() || type.pattern.empty() || type.name.size() > 100 || type.pattern.size() > 100)
            {
                error = "Name und Suchbegriff eines Aktivitätstyps sind erforderlich (höchstens 100 Zeichen)" + suffix;
                return false;
            }
            if (!is_valid_hhmm(type.start_time) || !is_valid_hhmm(type.end_time) ||
                minutes_of(type.start_time) >= minutes_of(type.end_time))
            {
                error = "Aktivitätstyp «" + type.name + "»" + suffix +
                        ": Start- und Endzeit müssen gültig sein und die Endzeit nach der Startzeit liegen";
                return false;
            }
            out.push_back(type);
        }
        return true;
    }

    nlohmann::json types_to_json(const std::vector<ActivityImportType> &types)
    {
        nlohmann::json out = nlohmann::json::array();
        for (const auto &type : types)
            out.push_back({{"name", type.name}, {"pattern", type.pattern}, {"start_time", type.start_time},
                           {"end_time", type.end_time}, {"enabled", type.enabled}});
        return out;
    }

    int minutes_of(const std::string &hhmm)
    {
        return std::stoi(hhmm.substr(0, 2)) * 60 + std::stoi(hhmm.substr(3, 2));
    }
} // namespace

bool is_valid_hhmm(const std::string &value)
{
    if (value.size() != 5 || value[2] != ':')
        return false;
    for (int i : {0, 1, 3, 4})
        if (!std::isdigit(static_cast<unsigned char>(value[i])))
            return false;
    int hours = std::stoi(value.substr(0, 2));
    int minutes = std::stoi(value.substr(3, 2));
    return hours <= 23 && minutes <= 59;
}

bool is_valid_import_date(const std::string &value)
{
    if (value.size() != 10 || value[4] != '-' || value[7] != '-')
        return false;
    for (int i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && !std::isdigit(static_cast<unsigned char>(value[i])))
            return false;
    int year = std::stoi(value.substr(0, 4));
    int month = std::stoi(value.substr(5, 2));
    int day = std::stoi(value.substr(8, 2));
    if (year < 2000 || year > 2100 || month < 1 || month > 12 || day < 1)
        return false;
    static const int days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int max_day = days_in_month[month - 1];
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    if (month == 2 && leap)
        max_day = 29;
    return day <= max_day;
}

std::optional<ActivityImportConfig> parse_activity_import_config(const nlohmann::json &body,
                                                                 const std::vector<std::string> &known_departments,
                                                                 std::string &error)
{
    if (!body.is_object() || !body.contains("legend") || !body["legend"].is_array() ||
        !body.contains("types") || !body["types"].is_array() ||
        !body.contains("departments") || !body["departments"].is_array())
    {
        error = "legend, types und departments müssen Listen sein";
        return std::nullopt;
    }

    ActivityImportConfig config;
    if (body["legend"].size() > kActivityImportMaxLegendEntries)
    {
        error = "Die Legende darf höchstens 100 Einträge enthalten";
        return std::nullopt;
    }
    std::set<std::string> folded_codes;
    for (const auto &entry : body["legend"])
    {
        ActivityImportLegendEntry legend;
        if (!entry.is_object() || !string_field(entry, "code", legend.code) || !string_field(entry, "label", legend.label))
        {
            error = "Ungültiger Legendeneintrag";
            return std::nullopt;
        }
        legend.code = trim_ascii(legend.code);
        legend.label = normalize_spaces(legend.label);
        if (!valid_code(legend.code))
        {
            error = "Legenden-Codes dürfen nicht leer sein, höchstens 20 Zeichen haben und keine Leerzeichen, Kommas oder Semikolons enthalten";
            return std::nullopt;
        }
        if (legend.label.size() > 100)
        {
            error = "Legendenbezeichnungen dürfen höchstens 100 Zeichen haben";
            return std::nullopt;
        }
        if (!folded_codes.insert(to_lower_ascii(legend.code)).second)
        {
            error = "Der Legenden-Code «" + legend.code + "» ist doppelt vorhanden";
            return std::nullopt;
        }
        config.legend.push_back(legend);
    }

    if (!parse_type_list(body["types"], "", config.types, error))
        return std::nullopt;

    std::set<std::string> seen_departments;
    for (const auto &entry : body["departments"])
    {
        ActivityImportDepartmentCodes mapping;
        if (!entry.is_object() || !string_field(entry, "department", mapping.department) ||
            !entry.contains("codes") || !entry["codes"].is_array())
        {
            error = "Ungültige Stufenzuordnung";
            return std::nullopt;
        }
        if (!known(known_departments, mapping.department))
        {
            error = "Unbekannte Stufe «" + mapping.department + "»";
            return std::nullopt;
        }
        if (!seen_departments.insert(mapping.department).second)
        {
            error = "Die Stufe «" + mapping.department + "» ist doppelt zugeordnet";
            return std::nullopt;
        }
        for (const auto &code_json : entry["codes"])
        {
            if (!code_json.is_string())
            {
                error = "Ungültiger Code in der Stufenzuordnung";
                return std::nullopt;
            }
            std::string code = trim_ascii(code_json.get<std::string>());
            bool in_legend = std::any_of(config.legend.begin(), config.legend.end(),
                                         [&](const ActivityImportLegendEntry &l) { return l.code == code; });
            if (!in_legend)
            {
                error = "Der Code «" + code + "» der Stufe «" + mapping.department + "» fehlt in der Legende";
                return std::nullopt;
            }
            if (!known(mapping.codes, code))
                mapping.codes.push_back(code);
        }
        if (entry.contains("types") && !entry["types"].is_null())
        {
            std::vector<ActivityImportType> types;
            if (!parse_type_list(entry["types"], mapping.department, types, error))
                return std::nullopt;
            if (types.empty())
            {
                error = "Die Stufe «" + mapping.department +
                        "» braucht mindestens einen eigenen Aktivitätstyp oder die Standardtypen";
                return std::nullopt;
            }
            mapping.types = std::move(types);
        }
        if (!mapping.codes.empty() || mapping.types)
            config.departments.push_back(mapping);
    }
    return config;
}

std::optional<std::vector<ActivityImportItem>> parse_activity_import_items(const nlohmann::json &items,
                                                                          const std::vector<std::string> &known_departments,
                                                                          std::string &error,
                                                                          bool collapse_duplicates)
{
    if (!items.is_array())
    {
        error = "items muss eine Liste sein";
        return std::nullopt;
    }
    if (items.size() > kActivityImportMaxItems)
    {
        error = "Es können höchstens 1000 Aktivitäten auf einmal importiert werden";
        return std::nullopt;
    }

    std::vector<ActivityImportItem> out;
    std::set<std::string> seen;
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const auto &entry = items[i];
        ActivityImportItem item;
        std::string row = "Zeile " + std::to_string(i + 1) + ": ";
        if (!entry.is_object() || !string_field(entry, "title", item.title) ||
            !string_field(entry, "date", item.date) ||
            !string_field(entry, "start_time", item.start_time) ||
            !string_field(entry, "end_time", item.end_time) ||
            !string_field(entry, "department", item.department))
        {
            error = row + "ungültiger Eintrag";
            return std::nullopt;
        }
        item.title = normalize_spaces(item.title);
        if (item.title.empty() || item.title.size() > kActivityImportMaxTitleLength)
        {
            error = row + "Titel fehlt oder ist zu lang";
            return std::nullopt;
        }
        if (!is_valid_import_date(item.date))
        {
            error = row + "ungültiges Datum";
            return std::nullopt;
        }
        if (!is_valid_hhmm(item.start_time) || !is_valid_hhmm(item.end_time) ||
            minutes_of(item.start_time) >= minutes_of(item.end_time))
        {
            error = row + "ungültige Start- oder Endzeit";
            return std::nullopt;
        }
        if (!known(known_departments, item.department))
        {
            error = row + "unbekannte Stufe «" + item.department + "»";
            return std::nullopt;
        }
        std::string key = item.department + '\n' + item.date + '\n' + to_lower_ascii(item.title);
        if (!collapse_duplicates || seen.insert(key).second)
            out.push_back(item);
    }
    return out;
}

std::string render_import_event_title(const std::string &template_title, const Activity &activity)
{
    std::string title = trim_ascii(replace_template_vars(template_title, activity));
    return title.empty() ? activity.title : title;
}

std::string render_import_event_body(const std::string &template_body, const Activity &activity)
{
    static const std::regex form_link(R"(\{\{formular_link(?:\|([^}]*))?\}\})", std::regex::icase);
    std::string body = std::regex_replace(template_body, form_link, "$1");

    Activity safe = activity;
    safe.title = html_escape(activity.title);
    safe.goal = html_escape(activity.goal);
    safe.location = html_escape(activity.location);
    for (auto &department : safe.departments)
        department = html_escape(department);
    safe.guiding_thread = escaped(activity.guiding_thread);
    safe.bad_weather_info = escaped(activity.bad_weather_info);
    for (auto &item : safe.tn_material)
        item = html_escape(item);
    for (auto &item : safe.material)
        item.name = html_escape(item.name);
    for (auto &program : safe.programs)
    {
        program.title = html_escape(program.title);
        program.description = html_escape(program.description);
    }
    return replace_template_vars(body, safe);
}

nlohmann::json activity_import_config_to_json(const ActivityImportConfig &config)
{
    nlohmann::json legend = nlohmann::json::array();
    for (const auto &entry : config.legend)
        legend.push_back({{"code", entry.code}, {"label", entry.label}});
    nlohmann::json departments = nlohmann::json::array();
    for (const auto &mapping : config.departments)
        departments.push_back({{"department", mapping.department},
                               {"codes", mapping.codes},
                               {"types", mapping.types ? types_to_json(*mapping.types) : nlohmann::json(nullptr)}});
    return {{"legend", legend}, {"types", types_to_json(config.types)}, {"departments", departments}};
}

nlohmann::json activity_import_item_to_json(const ActivityImportItem &item)
{
    return {{"title", item.title}, {"date", item.date}, {"start_time", item.start_time},
            {"end_time", item.end_time}, {"department", item.department}};
}

nlohmann::json activity_import_items_to_json(const std::vector<ActivityImportItem> &items)
{
    nlohmann::json out = nlohmann::json::array();
    for (const auto &item : items)
        out.push_back(activity_import_item_to_json(item));
    return out;
}

nlohmann::json activity_import_batch_to_json(const ActivityImportBatch &batch)
{
    auto optional_string = [](const std::optional<std::string> &value)
    { return value ? nlohmann::json(*value) : nlohmann::json(nullptr); };
    return {
        {"id", batch.id},
        {"file_name", batch.file_name},
        {"created_by_name", batch.created_by_name},
        {"activity_count", batch.activity_count},
        {"remaining_count", batch.remaining_count},
        {"modified_count", batch.modified_count},
        {"created_at", batch.created_at},
        {"undo_until", batch.undo_until},
        {"can_undo", batch.can_undo},
        {"undone_at", optional_string(batch.undone_at)},
        {"undone_by_name", optional_string(batch.undone_by_name)},
        {"undone_count", batch.undone_count ? nlohmann::json(*batch.undone_count) : nlohmann::json(nullptr)},
        {"publish_events", batch.publish_events},
        {"publication_count", batch.publication_count},
        {"published_count", batch.published_count},
        {"website_sync_running", batch.website_sync_running},
        {"website_sync_finished_at", optional_string(batch.website_sync_finished_at)},
        {"pending_website_deletions", batch.pending_website_deletions},
    };
}
