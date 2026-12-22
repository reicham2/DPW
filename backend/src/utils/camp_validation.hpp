#pragma once
#include "json.hpp"
#include <optional>
#include <string>
#include <vector>

// Whitelists and validation for the camp planning API (handlers/camps.cpp).
// Pure functions: no I/O, unit-tested in tests/test_camps.cpp.

enum class CampLevel
{
    Edit,   // members and managers
    Manage, // managers only
};

struct CampRef
{
    std::string column; // e.g. "category_id"
    std::string table;  // e.g. "camp_categories"
    std::string id;
};

struct CampResource
{
    std::string kind;  // URL segment, e.g. "periods"
    std::string table; // database table
    CampLevel level;
};

// Resource for a URL segment ("periods", "categories", …) or nullopt if unknown.
std::optional<CampResource> camp_resource(const std::string &kind);

struct CampValidation
{
    std::optional<std::string> error; // German message for a 400 response
    nlohmann::json fields = nlohmann::json::object(); // column -> value, safe to store
    std::vector<CampRef> refs;        // ids that must belong to the same camp
};

// Validates a request body for the resource (or kind "camp" for the camp itself).
// On create, required fields must be present; on update, only given fields are checked.
CampValidation validate_camp_fields(const std::string &kind, const nlohmann::json &body, bool create);

// Lagerdraht posts: one "draht" per camp day (needs a title) and any number of
// "instagram" posts (one caption, one carousel of at most 10 images).
constexpr size_t kInstagramImagesMax = 10;
constexpr size_t kInstagramCaptionMax = 2200;
constexpr size_t kInstagramHashtagMax = 30;
std::optional<std::string> check_camp_post(const std::string &kind, const std::string &title, const nlohmann::json &blocks);

bool is_uuid(const std::string &value);
bool is_iso_date(const std::string &value);
// Number of days of a period (inclusive) or -1 if the dates are invalid.
int camp_period_days(const std::string &start_date, const std::string &end_date);
