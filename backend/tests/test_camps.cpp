#include "utils/camp_validation.hpp"
#include "utils/camp_website.hpp"
#include "utils/permissions.hpp"
#include "infra/audit_actions.hpp"
#include "test_harness.hpp"

#include <string>

namespace
{
    UserRecord camp_user(const std::string &role = "Mitglied", const std::string &dept = "Pfadi")
    {
        UserRecord u;
        u.id = "u-1";
        u.role = role;
        u.department = dept;
        return u;
    }
} // namespace

TEST(camp_effective_role_members_departments_admins)
{
    auto u = camp_user();
    ASSERT_STR_EQ(camp_effective_role(u, std::string("member"), std::nullopt), "member");
    ASSERT_STR_EQ(camp_effective_role(u, std::string("manager"), std::string("Wölfe")), "manager");
    ASSERT_STR_EQ(camp_effective_role(u, std::nullopt, std::string("Pfadi")), "guest");
    ASSERT_STR_EQ(camp_effective_role(u, std::nullopt, std::string("Wölfe")), "");
    ASSERT_STR_EQ(camp_effective_role(u, std::nullopt, std::nullopt), "");
    ASSERT_STR_EQ(camp_effective_role(u, std::string("bogus"), std::nullopt), "");
    ASSERT_STR_EQ(camp_effective_role(camp_user("admin", ""), std::nullopt, std::nullopt), "manager");
}

TEST(camp_role_levels)
{
    ASSERT_TRUE(camp_role_can_manage("manager"));
    ASSERT_FALSE(camp_role_can_manage("member"));
    ASSERT_TRUE(camp_role_can_edit("member"));
    ASSERT_FALSE(camp_role_can_edit("guest"));
    ASSERT_TRUE(camp_role_can_read("guest"));
    ASSERT_FALSE(camp_role_can_read(""));
}

TEST(camp_resource_whitelist)
{
    ASSERT_TRUE(camp_resource("periods").has_value());
    ASSERT_TRUE(camp_resource("periods")->level == CampLevel::Manage);
    ASSERT_TRUE(camp_resource("activities")->level == CampLevel::Edit);
    ASSERT_STR_EQ(camp_resource("material-items")->table, "camp_material_items");
    ASSERT_FALSE(camp_resource("users").has_value());
    ASSERT_FALSE(camp_resource("members").has_value());
}

TEST(camp_validation_required_and_trim)
{
    auto v = validate_camp_fields("camp", {{"title", "  Sola  "}, {"department", ""}}, true);
    ASSERT_FALSE(v.error.has_value());
    ASSERT_STR_EQ(v.fields["title"].get<std::string>(), "Sola");
    ASSERT_TRUE(v.fields["department"].is_null());

    auto missing = validate_camp_fields("camp", nlohmann::json::object(), true);
    ASSERT_STR_EQ(*missing.error, "Titel ist erforderlich");
    auto blank = validate_camp_fields("camp", {{"title", "   "}}, false);
    ASSERT_STR_EQ(*blank.error, "Titel ist erforderlich");
    // Updates check only given fields.
    ASSERT_FALSE(validate_camp_fields("camp", {{"motto", "Harry Potter"}}, false).error.has_value());
}

TEST(camp_validation_rejects_bad_values)
{
    ASSERT_TRUE(validate_camp_fields("categories", {{"short", "LS"}, {"name", "Sport"}, {"color", "red"}}, true).error.has_value());
    ASSERT_TRUE(validate_camp_fields("categories", {{"short", "LS"}, {"name", "Sport"}, {"numbering_style", "x"}}, true).error.has_value());
    ASSERT_TRUE(validate_camp_fields("activities", {{"title", "Spiel"}, {"category_id", "no-uuid"}}, true).error.has_value());
    ASSERT_TRUE(validate_camp_fields("material-items", {{"list_id", "00000000-0000-0000-0000-000000000001"}, {"article", "Seil"}, {"quantity", -1}}, true).error.has_value());
    ASSERT_TRUE(validate_camp_fields("activities", {{"storyboard", "text"}}, false).error.has_value());
    ASSERT_TRUE(validate_camp_fields("activities", {{"storyboard", {{{"time", 5}}}}}, false).error.has_value());
    ASSERT_STR_EQ(*validate_camp_fields("schedule-entries", {{"start_offset", 600}, {"end_offset", 600}}, false).error,
                  "Das Ende muss nach dem Beginn liegen");
    ASSERT_STR_EQ(*validate_camp_fields("unknown", nlohmann::json::object(), true).error, "Unbekannter Bereich");
}

TEST(camp_validation_collects_refs)
{
    const std::string cat = "11111111-2222-3333-4444-555555555555";
    auto v = validate_camp_fields("activities", {{"title", "Spiel"}, {"category_id", cat}, {"progress_label_id", nullptr},
                                                 {"storyboard", {{{"time", "00:15"}, {"text", "Start"}, {"responsible", "Bi-Pi"}}}}},
                                  true);
    ASSERT_FALSE(v.error.has_value());
    ASSERT_EQ(v.refs.size(), static_cast<size_t>(1));
    ASSERT_STR_EQ(v.refs[0].table, "camp_categories");
    ASSERT_TRUE(v.fields["progress_label_id"].is_null());
    ASSERT_TRUE(v.fields["storyboard"].is_string());
}

TEST(camp_period_dates)
{
    ASSERT_TRUE(is_iso_date("2026-07-11"));
    ASSERT_FALSE(is_iso_date("2026-02-30"));
    ASSERT_FALSE(is_iso_date("11.07.2026"));
    ASSERT_EQ(camp_period_days("2026-07-11", "2026-07-11"), 1);
    ASSERT_EQ(camp_period_days("2026-07-11", "2026-07-20"), 10);
    ASSERT_EQ(camp_period_days("2026-07-20", "2026-07-11"), -1);
    ASSERT_STR_EQ(*validate_camp_fields("periods", {{"start_date", "2026-07-20"}, {"end_date", "2026-07-11"}}, true).error,
                  "Das Enddatum darf nicht vor dem Startdatum liegen");
    ASSERT_TRUE(validate_camp_fields("periods", {{"start_date", "2026-01-01"}, {"end_date", "2026-12-31"}}, true).error.has_value());
}

TEST(camp_uuid_check)
{
    ASSERT_TRUE(is_uuid("11111111-2222-3333-4444-555555555555"));
    ASSERT_FALSE(is_uuid("11111111-2222-3333-4444-55555555555"));
    ASSERT_FALSE(is_uuid("'; DROP TABLE camps; --"));
}

TEST(camp_routes_have_audit_labels)
{
    ASSERT_STR_EQ(audit_action("POST", "/camps/:id/posts/:pid/images")->label, "Lagerdraht: Bild — Ausführen/Erstellen");
    ASSERT_TRUE(audit_action("PUT", "/camps/:id/posts/:pid/website").has_value());
    auto action = audit_action("PATCH", "/camps/:id/:kind/:rid");
    ASSERT_TRUE(action.has_value());
    ASSERT_STR_EQ(action->resource_type, "camp");
    ASSERT_STR_EQ(audit_action("DELETE", "/camps/:id")->label, "Lager — Löschen");
}

TEST(camp_posts_are_validated)
{
    auto r = camp_resource("posts");
    ASSERT_TRUE(r.has_value());
    ASSERT_STR_EQ(r->table, "camp_posts");
    ASSERT_TRUE(r->level == CampLevel::Edit);
    auto missing = validate_camp_fields("posts", nlohmann::json{{"title", "Tag 1"}}, true);
    ASSERT_TRUE(missing.error.has_value());
    auto ok = validate_camp_fields("posts", nlohmann::json{{"title", "Tag 1"},
        {"blocks", nlohmann::json::array({{{"type", "paragraph"}, {"text", "Es war **toll**"}},
                                          {{"type", "list"}, {"items", {"a", "b"}}},
                                          {{"type", "images"}, {"image_ids", {"00000000-0000-0000-0000-000000000002"}}}})},
        {"period_id", "00000000-0000-0000-0000-000000000001"}, {"day_offset", 0}}, true);
    ASSERT_FALSE(ok.error.has_value());
    ASSERT_EQ(ok.refs.size(), static_cast<size_t>(1));
    ASSERT_FALSE(camp_resource("post-images").has_value());
    auto bad = validate_camp_fields("posts", nlohmann::json{{"blocks", nlohmann::json::array({{{"type", "video"}}})}}, false);
    ASSERT_TRUE(bad.error.has_value());
    auto bad_ids = validate_camp_fields("posts", nlohmann::json{{"blocks", nlohmann::json::array({{{"type", "images"}, {"image_ids", {"x"}}}})}}, false);
    ASSERT_TRUE(bad_ids.error.has_value());
    auto rich = validate_camp_fields("posts", nlohmann::json{{"kind", "instagram"},
        {"blocks", nlohmann::json::array({{{"type", "text"}, {"html", "<p>x</p>"}}})}}, false);
    ASSERT_FALSE(rich.error.has_value());
    ASSERT_TRUE(validate_camp_fields("posts", nlohmann::json{{"kind", "story"}}, false).error.has_value());
}

TEST(camp_post_kinds_follow_instagram_limits)
{
    ASSERT_TRUE(check_camp_post("draht", " ", nlohmann::json::array()).has_value());
    ASSERT_FALSE(check_camp_post("draht", "Tag 1", nlohmann::json::array()).has_value());
    auto ids = nlohmann::json::array();
    for (int i = 0; i < 11; ++i)
        ids.push_back("00000000-0000-0000-0000-000000000001");
    ASSERT_TRUE(check_camp_post("instagram", "", nlohmann::json::array({{{"type", "images"}, {"image_ids", ids}}})).has_value());
    ids.erase(ids.begin());
    ASSERT_FALSE(check_camp_post("instagram", "", nlohmann::json::array({{{"type", "images"}, {"image_ids", ids}},
                                                                         {{"type", "paragraph"}, {"text", "Hallo #pfadi"}}})).has_value());
    ASSERT_TRUE(check_camp_post("instagram", "", nlohmann::json::array({{{"type", "heading"}, {"text", "x"}}})).has_value());
    ASSERT_TRUE(check_camp_post("instagram", "", nlohmann::json::array({{{"type", "paragraph"}, {"text", std::string(2201, 'x')}}})).has_value());
    std::string tags;
    for (int i = 0; i < 31; ++i)
        tags += "#t ";
    ASSERT_TRUE(check_camp_post("instagram", "", nlohmann::json::array({{{"type", "paragraph"}, {"text", tags}}})).has_value());
}

TEST(camp_post_html_is_sanitized_for_the_website)
{
    ASSERT_STR_EQ(sanitize_camp_post_html("<h3 class=\"x\">Log</h3><p onclick=\"a()\">Hi <b>du</b><script>alert(1)</script></p>"),
                  "<h3>Log</h3><p>Hi <b>du</b></p>");
    ASSERT_STR_EQ(sanitize_camp_post_html("<a href=\"javascript:x\">a</a><a href='https://pfadi.ch/?a=1&b=2'>b</a>"),
                  "<a>a</a><a href=\"https://pfadi.ch/?a=1&amp;b=2\">b</a>");
    ASSERT_STR_EQ(sanitize_camp_post_html("1 < 2 <!-- x --><img src=x onerror=y><STYLE>p{}</style>ok"), "1 &lt; 2 ok");
}

TEST(camp_post_wp_html_builds_galleries)
{
    auto blocks = nlohmann::json::array({
        {{"type", "text"}, {"html", "<p>Hallo</p>"}},
        {{"type", "list"}, {"items", {"**Standort:** See"}}},
        {{"type", "images"}, {"image_ids", {"a", "missing"}}},
    });
    std::map<std::string, CampWpMediaRef> media{{"a", {"12", "https://site/b.jpg"}}};
    const std::string html = camp_post_wp_html(blocks, media);
    ASSERT_TRUE(html.find("<p>Hallo</p>") != std::string::npos);
    ASSERT_TRUE(html.find("<li><strong>Standort:</strong> See</li>") != std::string::npos);
    ASSERT_TRUE(html.find("<!-- wp:gallery") != std::string::npos);
    ASSERT_TRUE(html.find("wp-image-12") != std::string::npos);
    ASSERT_TRUE(camp_post_wp_html(nlohmann::json::array({{{"type", "images"}, {"image_ids", {"missing"}}}}), media).empty());
}
