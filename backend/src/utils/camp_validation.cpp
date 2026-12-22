#include "utils/camp_validation.hpp"

#include <ctime>
#include <regex>
#include <unordered_map>

namespace
{
    enum class FieldType
    {
        Text,
        Date,
        Int,
        Number,
        Bool,
        Color,
        Ref,
        Enum,
        Storyboard,
        PostBlocks,
        Uuid, // an id checked by the handler (no camp table reference)
    };

    struct Field
    {
        const char *name;
        FieldType type;
        bool required{false};
        bool nullable{false};
        size_t max_len{200};
        const char *ref_table{nullptr};
        std::vector<std::string> values{};
        const char *label{""};
    };

    const std::unordered_map<std::string, std::vector<Field>> &specs()
    {
        static const std::unordered_map<std::string, std::vector<Field>> s = {
            {"camp", {
                {"title", FieldType::Text, true, false, 120, nullptr, {}, "Titel"},
                {"short_title", FieldType::Text, false, false, 32, nullptr, {}, "Kurztitel"},
                {"motto", FieldType::Text, false, false, 200, nullptr, {}, "Motto"},
                {"department", FieldType::Text, false, true, 100, nullptr, {}, "Stufe"},
                {"address_name", FieldType::Text, false, false, 200, nullptr, {}, "Name"},
                {"address_street", FieldType::Text, false, false, 200, nullptr, {}, "Strasse"},
                {"address_zipcode", FieldType::Text, false, false, 20, nullptr, {}, "PLZ"},
                {"address_city", FieldType::Text, false, false, 100, nullptr, {}, "Ort"},
            }},
            {"periods", {
                {"description", FieldType::Text, false, false, 120, nullptr, {}, "Beschreibung"},
                {"start_date", FieldType::Date, true, false, 0, nullptr, {}, "Startdatum"},
                {"end_date", FieldType::Date, true, false, 0, nullptr, {}, "Enddatum"},
            }},
            {"categories", {
                {"short", FieldType::Text, true, false, 8, nullptr, {}, "Kürzel"},
                {"name", FieldType::Text, true, false, 80, nullptr, {}, "Name"},
                {"color", FieldType::Color, false, false, 0, nullptr, {}, "Farbe"},
                {"numbering_style", FieldType::Enum, false, false, 0, nullptr, {"1", "a", "A", "i", "I", "-"}, "Nummerierung"},
                {"position", FieldType::Int, false, false, 0, nullptr, {}, "Position"},
            }},
            {"progress-labels", {
                {"title", FieldType::Text, true, false, 60, nullptr, {}, "Titel"},
                {"position", FieldType::Int, false, false, 0, nullptr, {}, "Position"},
            }},
            {"activities", {
                {"title", FieldType::Text, true, false, 200, nullptr, {}, "Titel"},
                {"category_id", FieldType::Ref, true, false, 0, "camp_categories", {}, "Blockart"},
                {"progress_label_id", FieldType::Ref, false, true, 0, "camp_progress_labels", {}, "Status"},
                {"location", FieldType::Text, false, false, 200, nullptr, {}, "Ort"},
                {"story", FieldType::Text, false, false, 20000, nullptr, {}, "Roter Faden"},
                {"safety", FieldType::Text, false, false, 20000, nullptr, {}, "Sicherheitskonzept"},
                {"notes", FieldType::Text, false, false, 20000, nullptr, {}, "Notizen"},
                {"storyboard", FieldType::Storyboard, false, false, 0, nullptr, {}, "Programm"},
            }},
            {"schedule-entries", {
                {"activity_id", FieldType::Ref, true, false, 0, "camp_activities", {}, "Aktivität"},
                {"period_id", FieldType::Ref, true, false, 0, "camp_periods", {}, "Lagerabschnitt"},
                {"start_offset", FieldType::Int, true, false, 0, nullptr, {}, "Beginn"},
                {"end_offset", FieldType::Int, true, false, 0, nullptr, {}, "Ende"},
            }},
            {"material-lists", {
                {"name", FieldType::Text, true, false, 80, nullptr, {}, "Name"},
            }},
            {"material-items", {
                {"list_id", FieldType::Ref, true, false, 0, "camp_material_lists", {}, "Materialliste"},
                {"activity_id", FieldType::Ref, false, true, 0, "camp_activities", {}, "Aktivität"},
                {"period_id", FieldType::Ref, false, true, 0, "camp_periods", {}, "Lagerabschnitt"},
                {"article", FieldType::Text, true, false, 200, nullptr, {}, "Artikel"},
                {"quantity", FieldType::Number, false, true, 0, nullptr, {}, "Menge"},
                {"unit", FieldType::Text, false, false, 30, nullptr, {}, "Einheit"},
                {"done", FieldType::Bool, false, false, 0, nullptr, {}, "Erledigt"},
            }},
            {"posts", {
                {"period_id", FieldType::Ref, true, false, 0, "camp_periods", {}, "Lagerabschnitt"},
                {"day_offset", FieldType::Int, true, false, 0, nullptr, {}, "Tag"},
                {"kind", FieldType::Enum, false, false, 0, nullptr, {"draht", "instagram"}, "Art"},
                {"title", FieldType::Text, false, false, 200, nullptr, {}, "Titel"},
                {"blocks", FieldType::PostBlocks, false, false, 0, nullptr, {}, "Inhalt"},
                {"cover_image_id", FieldType::Uuid, false, true, 0, nullptr, {}, "Vorschaubild"},
            }},
        };
        return s;
    }

    std::string trim(const std::string &s)
    {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
            return "";
        const auto last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }

    size_t utf8_length(const std::string &s)
    {
        size_t n = 0;
        for (unsigned char c : s)
            if ((c & 0xc0) != 0x80)
                ++n;
        return n;
    }

    std::optional<std::string> check_storyboard(const nlohmann::json &v)
    {
        if (!v.is_array() || v.size() > 200)
            return "Programm muss eine Liste mit höchstens 200 Zeilen sein";
        for (const auto &row : v)
        {
            if (!row.is_object())
                return "Ungültige Programmzeile";
            for (const char *key : {"time", "text", "responsible"})
            {
                if (row.contains(key) && !row[key].is_string())
                    return "Ungültige Programmzeile";
                if (row.contains(key) && row[key].get<std::string>().size() > 20000)
                    return "Programmzeile ist zu lang";
            }
        }
        return std::nullopt;
    }

    bool is_uuid_like(const std::string &v)
    {
        static const std::regex re("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
        return std::regex_match(v, re);
    }

    // Lagerdraht content: a list of blocks (rich text, older plain-text blocks, images).
    std::optional<std::string> check_post_blocks(const nlohmann::json &v)
    {
        if (!v.is_array() || v.size() > 200)
            return "Inhalt muss eine Liste mit höchstens 200 Bausteinen sein";
        size_t total = 0;
        for (const auto &b : v)
        {
            if (!b.is_object() || !b.contains("type") || !b["type"].is_string())
                return "Ungültiger Baustein";
            const std::string type = b["type"].get<std::string>();
            if (type == "text")
            {
                // Rich text from the editor; the frontend sanitizes it for display.
                if (!b.contains("html") || !b["html"].is_string())
                    return "Ungültiger Textbaustein";
                total += b["html"].get<std::string>().size();
            }
            else if (type == "paragraph" || type == "heading" || type == "quote")
            {
                if (!b.contains("text") || !b["text"].is_string())
                    return "Ungültiger Textbaustein";
                total += b["text"].get<std::string>().size();
            }
            else if (type == "list")
            {
                if (!b.contains("items") || !b["items"].is_array() || b["items"].size() > 100)
                    return "Ungültige Liste";
                for (const auto &item : b["items"])
                {
                    if (!item.is_string())
                        return "Ungültige Liste";
                    total += item.get<std::string>().size();
                }
            }
            else if (type == "images")
            {
                if (!b.contains("image_ids") || !b["image_ids"].is_array() || b["image_ids"].size() > 30)
                    return "Ungültige Bildergalerie";
                for (const auto &id : b["image_ids"])
                    if (!id.is_string() || !is_uuid_like(id.get<std::string>()))
                        return "Ungültige Bildergalerie";
            }
            else
                return "Unbekannter Baustein";
            if (total > 100000)
                return "Der Beitrag ist zu lang";
        }
        return std::nullopt;
    }
} // namespace

std::optional<std::string> check_camp_post(const std::string &kind, const std::string &title, const nlohmann::json &blocks)
{
    if (kind == "draht")
    {
        if (trim(title).empty())
            return "Titel ist erforderlich";
        return std::nullopt;
    }
    if (kind != "instagram")
        return "Art ist ungültig";
    // Instagram: one caption and one carousel, like a real post.
    size_t images = 0, captions = 0;
    for (const auto &b : blocks)
    {
        const std::string type = b.value("type", "");
        if (type == "paragraph")
        {
            ++captions;
            const std::string text = b.value("text", "");
            if (utf8_length(text) > kInstagramCaptionMax)
                return "Die Caption ist zu lang (max. " + std::to_string(kInstagramCaptionMax) + " Zeichen)";
            size_t tags = 0;
            for (char c : text)
                if (c == '#')
                    ++tags;
            if (tags > kInstagramHashtagMax)
                return "Höchstens " + std::to_string(kInstagramHashtagMax) + " Hashtags";
        }
        else if (type == "images")
        {
            ++images;
            if (b.value("image_ids", nlohmann::json::array()).size() > kInstagramImagesMax)
                return "Ein Instagram-Post hat höchstens " + std::to_string(kInstagramImagesMax) + " Bilder";
        }
        else
            return "Ein Instagram-Post hat nur Bilder und eine Caption";
    }
    if (images > 1 || captions > 1)
        return "Ein Instagram-Post hat nur Bilder und eine Caption";
    return std::nullopt;
}

std::optional<CampResource> camp_resource(const std::string &kind)
{
    static const std::unordered_map<std::string, CampResource> resources = {
        {"periods", {"periods", "camp_periods", CampLevel::Manage}},
        {"categories", {"categories", "camp_categories", CampLevel::Manage}},
        {"progress-labels", {"progress-labels", "camp_progress_labels", CampLevel::Manage}},
        {"activities", {"activities", "camp_activities", CampLevel::Edit}},
        {"schedule-entries", {"schedule-entries", "camp_schedule_entries", CampLevel::Edit}},
        {"material-lists", {"material-lists", "camp_material_lists", CampLevel::Edit}},
        {"material-items", {"material-items", "camp_material_items", CampLevel::Edit}},
        {"posts", {"posts", "camp_posts", CampLevel::Edit}},
    };
    auto it = resources.find(kind);
    if (it == resources.end())
        return std::nullopt;
    return it->second;
}

bool is_uuid(const std::string &value)
{
    static const std::regex re("^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
    return std::regex_match(value, re);
}

bool is_iso_date(const std::string &value)
{
    static const std::regex re("^\\d{4}-\\d{2}-\\d{2}$");
    if (!std::regex_match(value, re))
        return false;
    std::tm tm{};
    tm.tm_year = std::stoi(value.substr(0, 4)) - 1900;
    tm.tm_mon = std::stoi(value.substr(5, 2)) - 1;
    tm.tm_mday = std::stoi(value.substr(8, 2));
    tm.tm_hour = 12;
    std::tm copy = tm;
    if (timegm(&copy) == -1)
        return false;
    return copy.tm_year == tm.tm_year && copy.tm_mon == tm.tm_mon && copy.tm_mday == tm.tm_mday;
}

int camp_period_days(const std::string &start_date, const std::string &end_date)
{
    if (!is_iso_date(start_date) || !is_iso_date(end_date))
        return -1;
    auto to_time = [](const std::string &d)
    {
        std::tm tm{};
        tm.tm_year = std::stoi(d.substr(0, 4)) - 1900;
        tm.tm_mon = std::stoi(d.substr(5, 2)) - 1;
        tm.tm_mday = std::stoi(d.substr(8, 2));
        tm.tm_hour = 12;
        return timegm(&tm);
    };
    const long diff = static_cast<long>(to_time(end_date) - to_time(start_date)) / 86400;
    return diff < 0 ? -1 : static_cast<int>(diff) + 1;
}

CampValidation validate_camp_fields(const std::string &kind, const nlohmann::json &body, bool create)
{
    CampValidation out;
    auto spec = specs().find(kind);
    if (spec == specs().end())
    {
        out.error = "Unbekannter Bereich";
        return out;
    }
    if (!body.is_object())
    {
        out.error = "Ungültiges JSON-Format";
        return out;
    }
    for (const auto &f : spec->second)
    {
        if (!body.contains(f.name))
        {
            if (create && f.required)
            {
                out.error = std::string(f.label) + " ist erforderlich";
                return out;
            }
            continue;
        }
        const auto &v = body[f.name];
        const std::string invalid = std::string(f.label) + " ist ungültig";
        if (v.is_null())
        {
            if (!f.nullable)
            {
                out.error = f.required ? std::string(f.label) + " ist erforderlich" : invalid;
                return out;
            }
            out.fields[f.name] = nullptr;
            continue;
        }
        switch (f.type)
        {
        case FieldType::Text:
        {
            if (!v.is_string())
            {
                out.error = invalid;
                return out;
            }
            std::string text = f.max_len > 1000 ? v.get<std::string>() : trim(v.get<std::string>());
            if (f.required && trim(text).empty())
            {
                out.error = std::string(f.label) + " ist erforderlich";
                return out;
            }
            if (utf8_length(text) > f.max_len)
            {
                out.error = std::string(f.label) + " ist zu lang (max. " + std::to_string(f.max_len) + " Zeichen)";
                return out;
            }
            if (f.nullable && text.empty())
                out.fields[f.name] = nullptr;
            else
                out.fields[f.name] = text;
            break;
        }
        case FieldType::Date:
            if (!v.is_string() || !is_iso_date(v.get<std::string>()))
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            break;
        case FieldType::Int:
            if (!v.is_number_integer() || v.get<long long>() < 0 || v.get<long long>() > 1000000)
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v.get<long long>();
            break;
        case FieldType::Number:
            if (!v.is_number() || v.get<double>() < 0 || v.get<double>() > 1e9)
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            break;
        case FieldType::Bool:
            if (!v.is_boolean())
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            break;
        case FieldType::Color:
        {
            static const std::regex re("^#[0-9a-fA-F]{6}$");
            if (!v.is_string() || !std::regex_match(v.get<std::string>(), re))
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            break;
        }
        case FieldType::Ref:
            if (!v.is_string() || !is_uuid(v.get<std::string>()))
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            out.refs.push_back({f.name, f.ref_table, v.get<std::string>()});
            break;
        case FieldType::Uuid:
            if (!v.is_string() || !is_uuid(v.get<std::string>()))
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            break;
        case FieldType::Enum:
        {
            bool ok = v.is_string();
            if (ok)
            {
                ok = false;
                for (const auto &allowed : f.values)
                    ok = ok || allowed == v.get<std::string>();
            }
            if (!ok)
            {
                out.error = invalid;
                return out;
            }
            out.fields[f.name] = v;
            break;
        }
        case FieldType::Storyboard:
            if (auto err = check_storyboard(v))
            {
                out.error = *err;
                return out;
            }
            out.fields[f.name] = v.dump();
            break;
        case FieldType::PostBlocks:
            if (auto err = check_post_blocks(v))
            {
                out.error = *err;
                return out;
            }
            out.fields[f.name] = v.dump();
            break;
        }
    }
    if (out.fields.contains("start_date") && out.fields.contains("end_date"))
    {
        const int days = camp_period_days(out.fields["start_date"], out.fields["end_date"]);
        if (days < 1)
            out.error = "Das Enddatum darf nicht vor dem Startdatum liegen";
        else if (days > 100)
            out.error = "Ein Lagerabschnitt darf höchstens 100 Tage dauern";
    }
    if (out.fields.contains("start_offset") && out.fields.contains("end_offset") &&
        out.fields["end_offset"].get<long long>() <= out.fields["start_offset"].get<long long>())
        out.error = "Das Ende muss nach dem Beginn liegen";
    return out;
}
