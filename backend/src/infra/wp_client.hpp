#pragma once
#include <string>
#include <optional>
#include "utils/activity_helpers.hpp"

class Database;

// WordPress / EventON REST API client.
// Config precedence: ENV (DPW_WP_*) -> admin app_settings.
// If any required value is empty the functions return nullopt (WordPress sync disabled).

struct WpEventResult
{
    std::string wp_event_id; // WordPress post ID as string
    // False when WordPress accepted the post but dropped the EventON start/end fields
    // (meta not exposed to the REST API); the website then shows EventON's default time.
    bool time_saved = true;
};

// Returns true if WordPress integration is configured.
bool wp_configured(Database &db);

// Create a new EventON event. Returns the WordPress post ID on success.
// department is used as the EventON "event_type" taxonomy term.
std::optional<WpEventResult> wp_create_event(const std::string &title,
                                             const std::string &body_html,
                                             const EventTimeWindow &time,
                                             const std::string &location,
                                             const std::string &department,
                                             Database &db);

// Update an existing EventON event by WordPress post ID.
std::optional<WpEventResult> wp_update_event(const std::string &wp_id,
                                             const std::string &title,
                                             const std::string &body_html,
                                             const EventTimeWindow &time,
                                             const std::string &location,
                                             const std::string &department,
                                             Database &db);

// Delete an EventON event by WordPress post ID. Returns true on success.
bool wp_delete_event(const std::string &wp_id, Database &db);
