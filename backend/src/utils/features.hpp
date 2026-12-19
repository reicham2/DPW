#pragma once
#include <optional>
#include <string>
#include <vector>

// Admin-switchable application features (issue #73). Each feature is stored as
// a boolean app setting `features.<id>` that defaults to enabled, so existing
// installations keep their behaviour until an admin switches something off.
struct FeatureDef
{
    const char *id;          // short id used in the API and frontend, e.g. "mail"
    const char *setting_key; // app_config key, e.g. "features.mail"
    bool admin_only_allowed{true}; // false for background features without a user
};

// A feature is on for everyone, only for system administrators, or off.
enum class FeatureMode
{
    All,
    Admin,
    Off,
};

const std::vector<FeatureDef> &feature_definitions();

// Returns the feature for `id` ("mail") or nullptr when unknown.
const FeatureDef *find_feature(const std::string &id);

// Maps a registered route pattern (e.g. "/activities/:id/form") to the
// feature that owns it. Routes of a disabled feature answer 403 centrally.
std::optional<std::string> feature_for_route(const std::string &route);

// Interprets a stored setting value; anything but an explicit "false" counts
// as enabled so a missing or malformed value never hides a feature.
bool feature_value_enabled(const std::optional<std::string> &value);

// "false" -> Off, "admin" -> Admin, anything else -> All.
FeatureMode feature_mode_from_value(const std::optional<std::string> &value);
// API value of a mode: true, false or "admin".
const char *feature_mode_setting(FeatureMode mode);
