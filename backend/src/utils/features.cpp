#include "utils/features.hpp"

namespace
{
    bool starts_with(const std::string &s, const char *prefix)
    {
        return s.rfind(prefix, 0) == 0;
    }
}

const std::vector<FeatureDef> &feature_definitions()
{
    static const std::vector<FeatureDef> defs = {
        {"mail", "features.mail"},
        {"notification_mail", "features.notification_mail", false},
        {"forms", "features.forms"},
        {"idea_box", "features.idea_box"},
        {"event_publication", "features.event_publication"},
        {"sharing", "features.sharing"},
        {"camp", "features.camp"},
    };
    return defs;
}

const FeatureDef *find_feature(const std::string &id)
{
    for (const auto &def : feature_definitions())
    {
        if (id == def.id)
            return &def;
    }
    return nullptr;
}

std::optional<std::string> feature_for_route(const std::string &route)
{
    // Mail composer, mail templates, drafts and the sent-mail history.
    if (route == "/send-mail" || starts_with(route, "/mail-templates") ||
        starts_with(route, "/activities/:id/mail-") || route == "/activities/:id/sent-mails")
        return std::string("features.mail");

    // Registration forms, their templates and the public form pages.
    if (starts_with(route, "/forms/") || starts_with(route, "/form-templates") ||
        route == "/activities/:id/form" || starts_with(route, "/activities/:id/form/") ||
        route == "/activities/:id/form-draft")
        return std::string("features.forms");

    if (starts_with(route, "/ideaBox"))
        return std::string("features.idea_box");

    // Website (WordPress) event publication and its templates.
    if (starts_with(route, "/event-templates") || route == "/activities/:id/event-template-context" ||
        route == "/activities/:id/event-publication")
        return std::string("features.event_publication");

    // Read-only share links and guest edit links, including the public pages.
    if (route == "/activities/:id/share" || route == "/activities/:id/guest-edit-link" ||
        starts_with(route, "/shared/") || starts_with(route, "/guest-edit/"))
        return std::string("features.sharing");

    // Camp planning (Lagerplanung) with all its sub-resources.
    if (route == "/camps" || starts_with(route, "/camps/"))
        return std::string("features.camp");

    return std::nullopt;
}

bool feature_value_enabled(const std::optional<std::string> &value)
{
    return !value || *value != "false";
}

FeatureMode feature_mode_from_value(const std::optional<std::string> &value)
{
    if (value && *value == "false")
        return FeatureMode::Off;
    if (value && *value == "admin")
        return FeatureMode::Admin;
    return FeatureMode::All;
}

const char *feature_mode_setting(FeatureMode mode)
{
    switch (mode)
    {
    case FeatureMode::Off:
        return "false";
    case FeatureMode::Admin:
        return "admin";
    default:
        return "true";
    }
}
