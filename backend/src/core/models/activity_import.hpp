#pragma once
#include <optional>
#include <string>
#include <vector>

// Configuration and history for importing activities from the annual Excel date list.

struct ActivityImportLegendEntry
{
    std::string code;
    std::string label;
};

struct ActivityImportType
{
    std::string name;
    std::string pattern;
    std::string start_time;
    std::string end_time;
    bool enabled{true};
};

struct ActivityImportDepartmentCodes
{
    std::string department;
    std::vector<std::string> codes;
    // The Stufe's own activity types; nullopt means it uses the default types.
    std::optional<std::vector<ActivityImportType>> types;
};

struct ActivityImportConfig
{
    std::vector<ActivityImportLegendEntry> legend;
    std::vector<ActivityImportType> types; // default types for every Stufe without its own
    std::vector<ActivityImportDepartmentCodes> departments;
};

// One activity the admin confirmed in the import preview.
struct ActivityImportItem
{
    std::string title;
    std::string date;
    std::string start_time;
    std::string end_time;
    std::string department;
};

struct ActivityImportBatch
{
    std::string id;
    std::string file_name;
    std::string created_by_name;
    int activity_count{0};
    int remaining_count{0};
    int modified_count{0};
    std::string created_at;
    std::string undo_until;
    bool can_undo{false};
    std::optional<std::string> undone_at;
    std::optional<std::string> undone_by_name;
    std::optional<int> undone_count;
    bool publish_events{false};
    // Event publications of the activities still in this batch, and how many reached the website.
    int publication_count{0};
    int published_count{0};
    bool website_sync_running{false};
    std::optional<std::string> website_sync_finished_at;
    // Website events of an undone batch that could not be removed yet.
    int pending_website_deletions{0};
};

// An imported activity whose Event still has to be created on the website.
struct ActivityImportPendingEvent
{
    std::string activity_id;
    std::string title;
    std::string body_html;
    std::string date;
    std::string start_time;
    std::string end_time;
    std::string location;
    std::string department;
};
