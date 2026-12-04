#include "utils/templates.hpp"
#include <algorithm>
#include "utils/strings.hpp"
#include "utils/activity_helpers.hpp"
#include <map>
#include <utility>
#include <charconv>
#include <regex>

// ── Template variable substitution ──────────────────────────────────────────

std::string replace_template_vars(const std::string &text, const Activity &act,
                                  const std::vector<UserRecord> &all_users)
{
    if (text.find("{{") == std::string::npos)
        return text;
    std::map<std::string, std::string> vars;
    vars["titel"] = act.title;
    vars["datum"] = format_date_long_de(act.date);
    vars["datum_kurz"] = format_date_short_de(act.date);
    vars["startzeit"] = act.start_time;
    vars["endzeit"] = act.end_time;
    vars["ort"] = act.location;
    {
        auto resolved = resolve_ids_to_display_names(act.responsible, all_users);
        std::string r;
        for (size_t i = 0; i < resolved.size(); ++i)
        {
            if (i)
                r += ", ";
            r += resolved[i];
        }
        vars["verantwortlich"] = r;
    }
    vars["abteilung"] = act.departments.size() == 1
        ? act.departments.front()
        : "\xe2\x80\x94";
    vars["ziel"] = act.goal;
    {
        std::string m;
        for (size_t i = 0; i < act.material.size(); ++i)
        {
            if (i)
                m += ", ";
            m += act.material[i].name;
        }
        vars["material"] = m.empty() ? "\xe2\x80\x94" : m;
    }
    {
        std::string tn;
        for (size_t i = 0; i < act.tn_material.size(); ++i)
        {
            if (i)
                tn += ", ";
            tn += act.tn_material[i];
        }
        vars["tn_material"] = tn.empty() ? "\xe2\x80\x94" : tn;
    }
    vars["schlechtwetter"] = act.bad_weather_info.value_or("\xe2\x80\x94");
    {
        std::string p;
        for (auto &pr : act.programs)
        {
            if (!p.empty())
                p += "\n";
            p += (pr.duration_minutes > 0 ? std::to_string(pr.duration_minutes) + " min" : std::string("\xe2\x80\x94"));
            p += " \xe2\x80\x93 " + pr.title;
            if (!pr.responsible.empty())
            {
                auto resolved_pr = resolve_ids_to_display_names(pr.responsible, all_users);
                std::string rj;
                for (size_t ri = 0; ri < resolved_pr.size(); ++ri)
                {
                    if (ri)
                        rj += ", ";
                    rj += resolved_pr[ri];
                }
                p += " (" + rj + ")";
            }
            if (!pr.description.empty())
                p += ": " + pr.description;
        }
        vars["programm"] = p.empty() ? "\xe2\x80\x94" : p;
    }

    const std::string guiding_thread_text = act.guiding_thread.value_or("");
    static const std::regex offset_date(R"(\{\{(datum|datum_kurz)\|(-?[0-9]+)\}\})",
                                        std::regex::icase);
    const auto replace_other_vars = [&vars, &act](std::string segment)
    {
        std::string expanded;
        size_t consumed = 0;
        for (std::sregex_iterator it(segment.begin(), segment.end(), offset_date), end; it != end; ++it)
        {
            const auto &match = *it;
            const std::string number = match[2].str();
            int days = 0;
            const auto parsed = std::from_chars(number.data(), number.data() + number.size(), days);
            const auto shifted = parsed.ec == std::errc{} && parsed.ptr == number.data() + number.size()
                ? shift_iso_date(act.date, days) : std::nullopt;
            const size_t pos = static_cast<size_t>(match.position());
            expanded.append(segment, consumed, pos - consumed);
            expanded += shifted
                ? (to_lower_ascii(match[1].str()) == "datum"
                    ? format_date_long_de(*shifted) : format_date_short_de(*shifted))
                : match.str();
            consumed = pos + static_cast<size_t>(match.length());
        }
        expanded.append(segment, consumed, std::string::npos);
        for (const auto &[key, val] : vars)
        {
            std::string placeholder = "{{" + key + "}}";
            size_t pos = 0;
            while ((pos = expanded.find(placeholder, pos)) != std::string::npos)
            {
                expanded.replace(pos, placeholder.size(), val);
                pos += val.size();
            }
        }
        return expanded;
    };

    // Keep placeholder-like text inside the story literal.
    const std::string placeholder = "{{roter_faden}}";
    const std::string guiding_thread = act.guiding_thread.value_or("\xe2\x80\x94");
    std::string result;
    size_t cursor = 0;
    size_t pos;
    while (true)
    {
        pos = text.find(placeholder, cursor);
        const size_t story_pos = guiding_thread_text.empty() ? std::string::npos : text.find(guiding_thread_text, cursor);
        if (story_pos != std::string::npos && (pos == std::string::npos || story_pos < pos))
        {
            result += replace_other_vars(text.substr(cursor, story_pos - cursor));
            result += guiding_thread_text;
            cursor = story_pos + guiding_thread_text.size();
            continue;
        }
        if (pos == std::string::npos)
            break;
        result += replace_other_vars(text.substr(cursor, pos - cursor));
        result += guiding_thread;
        cursor = pos + placeholder.size();
    }
    result += replace_other_vars(text.substr(cursor));
    return result;
}

// ── JSON parsing helpers ────────────────────────────────────────────────────

std::string str_field(const nlohmann::json &j, const char *key, const std::string &def)
{
    if (j.contains(key) && j[key].is_string())
        return j[key].get<std::string>();
    return def;
}

ActivityInput parse_activity_input(const nlohmann::json &j)
{
    ActivityInput input;
    input.title = str_field(j, "title");
    input.date = str_field(j, "date");
    input.start_time = str_field(j, "start_time");
    input.end_time = str_field(j, "end_time");
    input.goal = str_field(j, "goal");
    input.guiding_thread_present = j.contains("guiding_thread");
    if (input.guiding_thread_present && j["guiding_thread"].is_string())
    {
        std::string guiding_thread = j["guiding_thread"].get<std::string>();
        if (!guiding_thread.empty())
            input.guiding_thread = std::move(guiding_thread);
    }
    input.location = str_field(j, "location");
    if (j.contains("responsible") && j["responsible"].is_array())
    {
        for (auto &r : j["responsible"])
            if (r.is_string())
                input.responsible.push_back(r.get<std::string>());
    }
    if (j.contains("departments") && j["departments"].is_array())
    {
        for (const auto &department : j["departments"])
        {
            if (!department.is_string())
                continue;
            const auto name = department.get<std::string>();
            if (!name.empty() && std::find(input.departments.begin(), input.departments.end(), name) == input.departments.end())
                input.departments.push_back(name);
        }
    }
    else if (j.contains("department") && j["department"].is_string())
    {
        input.departments.push_back(j["department"].get<std::string>());
    }
    if (j.contains("bad_weather_info") && j["bad_weather_info"].is_string())
    {
        std::string bwi = j["bad_weather_info"].get<std::string>();
        if (!bwi.empty())
            input.bad_weather_info = bwi;
    }
    if (j.contains("siko_text") && j["siko_text"].is_string())
    {
        std::string st = j["siko_text"].get<std::string>();
        if (!st.empty())
            input.siko_text = st;
    }
    if (j.contains("planned_participants_estimate"))
    {
        if (j["planned_participants_estimate"].is_number_integer())
        {
            int value = j["planned_participants_estimate"].get<int>();
            if (value >= 0)
                input.planned_participants_estimate = value;
        }
        else if (j["planned_participants_estimate"].is_number())
        {
            int value = static_cast<int>(j["planned_participants_estimate"].get<double>());
            if (value >= 0)
                input.planned_participants_estimate = value;
        }
    }
    if (j.contains("material") && j["material"].is_array())
    {
        for (auto &m : j["material"])
        {
            MaterialItem mi;
            if (m.is_string())
            {
                mi.name = m.get<std::string>();
            }
            else if (m.is_object())
            {
                mi.name = str_field(m, "name");
                if (m.contains("responsible") && m["responsible"].is_array())
                {
                    for (auto &r : m["responsible"])
                        if (r.is_string())
                            mi.responsible.push_back(r.get<std::string>());
                }
                else if (m.contains("responsible") && m["responsible"].is_string())
                {
                    std::string rs = m["responsible"].get<std::string>();
                    if (!rs.empty())
                        mi.responsible.push_back(rs);
                }
            }
            if (!mi.name.empty())
                input.material.push_back(mi);
        }
    }
    if (j.contains("tn_material") && j["tn_material"].is_array())
    {
        for (auto &m : j["tn_material"])
        {
            if (m.is_string())
            {
                std::string name = m.get<std::string>();
                if (!name.empty())
                    input.tn_material.push_back(name);
            }
        }
    }
    if (j.contains("programs") && j["programs"].is_array())
    {
        for (auto &p : j["programs"])
        {
            ProgramInput pi;
            if (p.contains("duration_minutes") && p["duration_minutes"].is_number())
                pi.duration_minutes = p["duration_minutes"].get<int>();
            pi.title = str_field(p, "title");
            pi.description = str_field(p, "description");
            if (p.contains("responsible") && p["responsible"].is_array())
            {
                for (auto &r : p["responsible"])
                    if (r.is_string())
                        pi.responsible.push_back(r.get<std::string>());
            }
            else if (p.contains("responsible") && p["responsible"].is_string())
            {
                std::string rs = p["responsible"].get<std::string>();
                if (!rs.empty())
                    pi.responsible.push_back(rs);
            }
            input.programs.push_back(pi);
        }
    }
    return input;
}

bool valid_activity_department_input(const nlohmann::json &j)
{
    if (j.contains("department") && !j["department"].is_null() && !j["department"].is_string())
        return false;
    if (!j.contains("departments"))
        return true;
    if (!j["departments"].is_array())
        return false;

    std::vector<std::string> departments;
    for (const auto &department : j["departments"])
    {
        if (!department.is_string() || department.get<std::string>().empty())
            return false;
        const auto name = department.get<std::string>();
        if (std::find(departments.begin(), departments.end(), name) != departments.end())
            return false;
        departments.push_back(name);
    }
    if (j.contains("department") && j["department"].is_string())
        return departments.size() == 1 && departments.front() == j["department"].get<std::string>();
    return true;
}
