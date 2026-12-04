#pragma once
#include <string>
#include <vector>
#include <optional>
#include "core/models/activity.hpp"
#include "core/models/user.hpp"
#include "core/models/notification.hpp"

class Database;

std::string activity_absolute_link(Database &db, const std::string &activity_id);
std::string format_date_ddmmyyyy(const std::string &iso);

// Start and end of an activity as EventON stores them (evcal_srow/evcal_erow): the
// local wall-clock time read as UTC, so 18:00 is sent as 18:00 UTC in summer and winter.
struct EventTimeWindow
{
    long start_unix;
    long end_unix;
};
// date "YYYY-MM-DD", times "HH:MM". An end before the start ends on the next day; a
// missing or invalid end ends the event at its start. nullopt for an invalid date or start.
std::optional<EventTimeWindow> eventon_time_window(const std::string &date,
                                                   const std::string &start_time,
                                                   const std::string &end_time);
std::string join_display(const std::vector<std::string> &items);
std::vector<std::string> unique_names_from_material(const std::vector<MaterialItem> &material);
bool user_in_assignee_list(const std::vector<std::string> &assignees, const UserRecord &user);
bool contains_name_ci(const std::vector<std::string> &names, const std::string &needle);
std::string normalize_assignee_key(const std::string &name);
bool user_matches_assignee(const UserRecord &user, const std::string &assignee);
std::vector<std::string> newly_assigned_users_from_material_delta(const std::vector<MaterialItem> &old_material,
                                                                   const std::vector<MaterialItem> &new_material);

bool is_uuid_format(const std::string &s);
std::vector<std::string> resolve_ids_to_display_names(
    const std::vector<std::string> &entries,
    const std::vector<UserRecord> &all_users);

nlohmann::json notification_to_json(const NotificationRecord &n);
