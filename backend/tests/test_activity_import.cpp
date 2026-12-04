#include "utils/activity_import.hpp"
#include "infra/audit_actions.hpp"
#include "test_harness.hpp"

#include <string>
#include <vector>

namespace
{
    const std::vector<std::string> kDepartments = {"Allgemein", "Pfadi", "Wölfe", "Biber"};

    nlohmann::json valid_config()
    {
        return {
            {"legend", {{{"code", "P"}, {"label", "Pfader"}}, {{"code", "PI"}, {"label", "Pios"}}, {{"code", "W"}, {"label", "Wölfli"}}}},
            {"types", {{{"name", "Aktivität"}, {"pattern", "Aktivität"}, {"start_time", "13:00"}, {"end_time", "16:00"}}}},
            {"departments", {{{"department", "Pfadi"}, {"codes", {"P", "PI", "P"}}}, {{"department", "Biber"}, {"codes", nlohmann::json::array()}}}},
        };
    }

    nlohmann::json item(const std::string &title, const std::string &date, const std::string &department)
    {
        return {{"title", title}, {"date", date}, {"start_time", "13:00"}, {"end_time", "16:00"}, {"department", department}};
    }
} // namespace

TEST(activity_import_time_and_date_validation)
{
    ASSERT_TRUE(is_valid_hhmm("00:00"));
    ASSERT_TRUE(is_valid_hhmm("23:59"));
    ASSERT_FALSE(is_valid_hhmm("24:00"));
    ASSERT_FALSE(is_valid_hhmm("9:00"));
    ASSERT_FALSE(is_valid_hhmm("12:60"));
    ASSERT_TRUE(is_valid_import_date("2027-01-09"));
    ASSERT_TRUE(is_valid_import_date("2028-02-29"));
    ASSERT_FALSE(is_valid_import_date("2027-02-29"));
    ASSERT_FALSE(is_valid_import_date("2027-13-01"));
    ASSERT_FALSE(is_valid_import_date("09.01.2027"));
    ASSERT_FALSE(is_valid_import_date("1999-12-31"));
}

TEST(activity_import_config_accepts_and_normalizes)
{
    std::string error;
    auto config = parse_activity_import_config(valid_config(), kDepartments, error);
    ASSERT_TRUE(config.has_value());
    ASSERT_EQ(config->legend.size(), static_cast<std::size_t>(3));
    ASSERT_EQ(config->types.size(), static_cast<std::size_t>(1));
    ASSERT_TRUE(config->types[0].enabled);
    // Duplicate codes collapse and departments without codes are dropped.
    ASSERT_EQ(config->departments.size(), static_cast<std::size_t>(1));
    ASSERT_EQ(config->departments[0].codes.size(), static_cast<std::size_t>(2));
}

TEST(activity_import_config_rejects_invalid_input)
{
    std::string error;
    auto unknown_code = valid_config();
    unknown_code["departments"][0]["codes"] = {"X"};
    ASSERT_FALSE(parse_activity_import_config(unknown_code, kDepartments, error).has_value());
    ASSERT_TRUE(error.find("Legende") != std::string::npos);

    auto unknown_department = valid_config();
    unknown_department["departments"][0]["department"] = "Rover";
    ASSERT_FALSE(parse_activity_import_config(unknown_department, kDepartments, error).has_value());

    auto duplicate_code = valid_config();
    duplicate_code["legend"].push_back({{"code", "p"}, {"label", "doppelt"}});
    ASSERT_FALSE(parse_activity_import_config(duplicate_code, kDepartments, error).has_value());

    auto spaced_code = valid_config();
    spaced_code["legend"][0]["code"] = "P I";
    ASSERT_FALSE(parse_activity_import_config(spaced_code, kDepartments, error).has_value());

    auto reversed_times = valid_config();
    reversed_times["types"][0]["start_time"] = "16:00";
    reversed_times["types"][0]["end_time"] = "13:00";
    ASSERT_FALSE(parse_activity_import_config(reversed_times, kDepartments, error).has_value());

    auto empty_pattern = valid_config();
    empty_pattern["types"][0]["pattern"] = "   ";
    ASSERT_FALSE(parse_activity_import_config(empty_pattern, kDepartments, error).has_value());

    ASSERT_FALSE(parse_activity_import_config(nlohmann::json::object(), kDepartments, error).has_value());
}

TEST(activity_import_config_department_types)
{
    std::string error;
    auto config_json = valid_config();
    config_json["departments"][0]["types"] = {
        {{"name", "Pfadi-Aktivität"}, {"pattern", " Aktivität "}, {"start_time", "14:00"}, {"end_time", "17:00"}}};
    // A Stufe with own types but no codes is kept so its types are not lost.
    config_json["departments"][1]["types"] = {
        {{"name", "Biber"}, {"pattern", "Biber"}, {"start_time", "09:00"}, {"end_time", "11:00"}, {"enabled", false}}};
    config_json["departments"].push_back({{"department", "Wölfe"}, {"codes", {"W"}}, {"types", nullptr}});
    auto config = parse_activity_import_config(config_json, kDepartments, error);
    ASSERT_TRUE(config.has_value());
    ASSERT_EQ(config->departments.size(), static_cast<std::size_t>(3));
    ASSERT_TRUE(config->departments[0].types.has_value());
    ASSERT_STR_EQ(config->departments[0].types->at(0).pattern, "Aktivität");
    ASSERT_STR_EQ(config->departments[0].types->at(0).start_time, "14:00");
    ASSERT_TRUE(config->departments[1].codes.empty());
    ASSERT_FALSE(config->departments[1].types->at(0).enabled);
    ASSERT_FALSE(config->departments[2].types.has_value()); // uses the default types

    auto json = activity_import_config_to_json(*config);
    ASSERT_STR_EQ(json["departments"][0]["types"][0]["name"].get<std::string>(), "Pfadi-Aktivität");
    ASSERT_TRUE(json["departments"][2]["types"].is_null());

    auto empty_own = valid_config();
    empty_own["departments"][0]["types"] = nlohmann::json::array();
    ASSERT_FALSE(parse_activity_import_config(empty_own, kDepartments, error).has_value());
    ASSERT_TRUE(error.find("Pfadi") != std::string::npos);

    auto reversed_own = valid_config();
    reversed_own["departments"][0]["types"] = {
        {{"name", "Abend"}, {"pattern", "Abend"}, {"start_time", "21:00"}, {"end_time", "18:00"}}};
    ASSERT_FALSE(parse_activity_import_config(reversed_own, kDepartments, error).has_value());
    ASSERT_TRUE(error.find("Stufe «Pfadi»") != std::string::npos);

    auto not_a_list = valid_config();
    not_a_list["departments"][0]["types"] = "Aktivität";
    ASSERT_FALSE(parse_activity_import_config(not_a_list, kDepartments, error).has_value());
}

TEST(activity_import_items_validate_and_collapse)
{
    std::string error;
    nlohmann::json items = nlohmann::json::array({
        item("  Aktivität \n KaTa ", "2027-09-25", "Pfadi"),
        item("aktivität kata", "2027-09-25", "Pfadi"),
        item("Aktivität KaTa", "2027-09-25", "Wölfe"),
    });
    auto collapsed = parse_activity_import_items(items, kDepartments, error);
    ASSERT_TRUE(collapsed.has_value());
    ASSERT_EQ(collapsed->size(), static_cast<std::size_t>(2));
    ASSERT_STR_EQ((*collapsed)[0].title, "Aktivität KaTa");

    auto aligned = parse_activity_import_items(items, kDepartments, error, false);
    ASSERT_TRUE(aligned.has_value());
    ASSERT_EQ(aligned->size(), static_cast<std::size_t>(3));
}

TEST(activity_import_items_reject_invalid_rows)
{
    std::string error;
    ASSERT_FALSE(parse_activity_import_items(nlohmann::json::array({item("", "2027-01-09", "Pfadi")}), kDepartments, error).has_value());
    ASSERT_FALSE(parse_activity_import_items(nlohmann::json::array({item("A", "2027-02-30", "Pfadi")}), kDepartments, error).has_value());
    ASSERT_FALSE(parse_activity_import_items(nlohmann::json::array({item("A", "2027-01-09", "Rover")}), kDepartments, error).has_value());
    ASSERT_TRUE(error.find("Zeile 1") != std::string::npos);
    auto bad_time = item("A", "2027-01-09", "Pfadi");
    bad_time["end_time"] = "12:00";
    ASSERT_FALSE(parse_activity_import_items(nlohmann::json::array({bad_time}), kDepartments, error).has_value());
    ASSERT_FALSE(parse_activity_import_items(nlohmann::json::object(), kDepartments, error).has_value());

    nlohmann::json too_many = nlohmann::json::array();
    for (std::size_t i = 0; i <= kActivityImportMaxItems; ++i)
        too_many.push_back(item("A", "2027-01-09", "Pfadi"));
    ASSERT_FALSE(parse_activity_import_items(too_many, kDepartments, error).has_value());
}

TEST(activity_import_audit_labels)
{
    ASSERT_FALSE(audit_action("POST", "/admin/activity-import/preview").has_value());
    auto undo = audit_action("POST", "/admin/activity-import/batches/:id/undo");
    ASSERT_TRUE(undo.has_value());
    ASSERT_STR_EQ(undo->resource_type, "activity");
}

namespace
{
    Activity imported_activity()
    {
        Activity a;
        a.id = "a-1";
        a.title = "Aktivität <KaTa> & Co";
        a.date = "2027-09-25";
        a.start_time = "13:00";
        a.end_time = "16:00";
        a.departments = {"Pfadi"};
        return a;
    }
} // namespace

TEST(activity_import_event_title_uses_template_or_activity_title)
{
    auto activity = imported_activity();
    ASSERT_STR_EQ(render_import_event_title("{{titel}} am {{datum_kurz}}", activity), "Aktivität <KaTa> & Co am 25.09.2027");
    ASSERT_STR_EQ(render_import_event_title("", activity), "Aktivität <KaTa> & Co");
    ASSERT_STR_EQ(render_import_event_title("   ", activity), "Aktivität <KaTa> & Co");
}

TEST(activity_import_event_body_escapes_values_and_drops_form_links)
{
    auto activity = imported_activity();
    std::string body = render_import_event_body(
        "<p><strong>{{titel}}</strong> {{startzeit}}–{{endzeit}} ({{abteilung}})</p>"
        "<p>{{formular_link|Jetzt anmelden}} {{formular_link}} Anmeldung bis {{datum_kurz|-7}}</p>",
        activity);
    ASSERT_STR_EQ(body,
                  "<p><strong>Aktivität &lt;KaTa&gt; &amp; Co</strong> 13:00–16:00 (Pfadi)</p>"
                  "<p>Jetzt anmelden  Anmeldung bis 18.09.2027</p>");
    ASSERT_STR_EQ(render_import_event_body("", activity), "");
}
