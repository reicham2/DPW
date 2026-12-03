#pragma once
#include <optional>
#include <string>
#include <vector>

#include "core/models/activity.hpp"
#include "core/models/activity_import.hpp"
#include "json.hpp"

// Imported activities can be removed as a whole for this many days after the import.
constexpr int kActivityImportUndoDays = 14;
constexpr std::size_t kActivityImportMaxItems = 1000;
constexpr std::size_t kActivityImportMaxTitleLength = 300;
constexpr std::size_t kActivityImportMaxFileNameLength = 255;
constexpr std::size_t kActivityImportMaxLegendEntries = 100;
constexpr std::size_t kActivityImportMaxTypes = 50;

bool is_valid_hhmm(const std::string &value);
// Strict YYYY-MM-DD calendar date between years 2000 and 2100.
bool is_valid_import_date(const std::string &value);

// Validates an admin-submitted configuration. Departments must already exist and
// every mapped code must be part of the submitted legend.
std::optional<ActivityImportConfig> parse_activity_import_config(const nlohmann::json &body,
                                                                 const std::vector<std::string> &known_departments,
                                                                 std::string &error);

// Validates confirmed preview rows. With collapse_duplicates, identical rows (same
// department, date and title, ignoring ASCII case and spacing) are collapsed into one.
std::optional<std::vector<ActivityImportItem>> parse_activity_import_items(const nlohmann::json &items,
                                                                          const std::vector<std::string> &known_departments,
                                                                          std::string &error,
                                                                          bool collapse_duplicates = true);

// Event content for an imported activity from a Stufe's default Event template,
// matching the manual "Als Event veröffentlichen" preview: without a template the
// title is the activity title and the content stays empty. Variable values are
// HTML-escaped in the content; {{formular_link}} becomes its label (imported
// activities have no signup form).
std::string render_import_event_title(const std::string &template_title, const Activity &activity);
std::string render_import_event_body(const std::string &template_body, const Activity &activity);

nlohmann::json activity_import_config_to_json(const ActivityImportConfig &config);
nlohmann::json activity_import_item_to_json(const ActivityImportItem &item);
nlohmann::json activity_import_items_to_json(const std::vector<ActivityImportItem> &items);
nlohmann::json activity_import_batch_to_json(const ActivityImportBatch &batch);
