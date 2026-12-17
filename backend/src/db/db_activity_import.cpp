#include "db/database.hpp"
#include "utils/activity_import.hpp"
#include "json.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <stdexcept>
#include <string>

// ── Activity import from the annual Excel date list ─────────────────────────

namespace
{
    void exec_or_throw(PGconn *conn, const char *sql, const char *context)
    {
        PGresult *r = PQexec(conn, sql);
        ExecStatusType s = PQresultStatus(r);
        PQclear(r);
        if (s != PGRES_COMMAND_OK && s != PGRES_TUPLES_OK)
            throw std::runtime_error(std::string(context) + ": " + PQerrorMessage(conn));
    }

    PGresult *query_or_throw(PGconn *conn, const char *sql, int count, const char *const *params,
                             const char *context)
    {
        PGresult *r = PQexecParams(conn, sql, count, nullptr, params, nullptr, nullptr, 0);
        ExecStatusType s = PQresultStatus(r);
        if (s != PGRES_COMMAND_OK && s != PGRES_TUPLES_OK)
        {
            std::string err = PQresultErrorMessage(r);
            PQclear(r);
            throw std::runtime_error(std::string(context) + ": " + err);
        }
        return r;
    }

    std::string value_or_empty(PGresult *r, int row, int col)
    {
        return PQgetisnull(r, row, col) ? std::string() : std::string(PQgetvalue(r, row, col));
    }

    std::string items_param(const std::vector<ActivityImportItem> &items)
    {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto &item : items)
            arr.push_back({{"title", item.title}, {"date", item.date}, {"start_time", item.start_time},
                           {"end_time", item.end_time}, {"department", item.department}});
        return arr.dump();
    }

    constexpr const char *kActivityColumns =
        "id, title, date::text AS date, start_time, end_time, goal, guiding_thread, location, responsible, "
        "department, material, tn_material, siko_text, bad_weather_info, planned_participants_estimate, "
        "created_at, updated_at";

    constexpr const char *kIsoTimestamp = "'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"'";
} // namespace

ActivityImportConfig Database::get_activity_import_config()
{
    ensure_connected();
    ActivityImportConfig config;

    PGresult *r = query_or_throw(conn_,
                                 "SELECT code, label FROM activity_import_legend ORDER BY sort_order, code",
                                 0, nullptr, "get_activity_import_config legend");
    for (int i = 0; i < PQntuples(r); ++i)
        config.legend.push_back({value_or_empty(r, i, 0), value_or_empty(r, i, 1)});
    PQclear(r);

    r = query_or_throw(conn_,
                       "SELECT name, pattern, start_time, end_time, enabled FROM activity_import_types "
                       "ORDER BY sort_order, created_at, name",
                       0, nullptr, "get_activity_import_config types");
    for (int i = 0; i < PQntuples(r); ++i)
    {
        ActivityImportType type;
        type.name = value_or_empty(r, i, 0);
        type.pattern = value_or_empty(r, i, 1);
        type.start_time = value_or_empty(r, i, 2);
        type.end_time = value_or_empty(r, i, 3);
        type.enabled = value_or_empty(r, i, 4) == "t";
        config.types.push_back(type);
    }
    PQclear(r);

    r = query_or_throw(conn_,
                       "SELECT m.department, array_agg(m.code ORDER BY l.sort_order, l.code) "
                       "FROM activity_import_department_codes m "
                       "JOIN activity_import_legend l ON l.code = m.code "
                       "GROUP BY m.department ORDER BY m.department",
                       0, nullptr, "get_activity_import_config departments");
    for (int i = 0; i < PQntuples(r); ++i)
        config.departments.push_back({value_or_empty(r, i, 0), parse_pg_array(PQgetvalue(r, i, 1)), std::nullopt});
    PQclear(r);

    // A Stufe with own types uses only those; the others use config.types.
    r = query_or_throw(conn_,
                       "SELECT department, name, pattern, start_time, end_time, enabled "
                       "FROM activity_import_department_types ORDER BY department, sort_order, created_at, name",
                       0, nullptr, "get_activity_import_config department types");
    for (int i = 0; i < PQntuples(r); ++i)
    {
        const std::string department = value_or_empty(r, i, 0);
        auto mapping = std::find_if(config.departments.begin(), config.departments.end(),
                                    [&](const ActivityImportDepartmentCodes &m) { return m.department == department; });
        if (mapping == config.departments.end())
        {
            config.departments.push_back({department, {}, std::nullopt});
            mapping = std::prev(config.departments.end());
        }
        if (!mapping->types)
            mapping->types.emplace();
        mapping->types->push_back({value_or_empty(r, i, 1), value_or_empty(r, i, 2), value_or_empty(r, i, 3),
                                   value_or_empty(r, i, 4), value_or_empty(r, i, 5) == "t"});
    }
    PQclear(r);
    return config;
}

void Database::replace_activity_import_config(const ActivityImportConfig &config)
{
    ensure_connected();
    nlohmann::json legend = nlohmann::json::array();
    for (const auto &entry : config.legend)
        legend.push_back({{"code", entry.code}, {"label", entry.label}});
    nlohmann::json types = nlohmann::json::array();
    for (const auto &type : config.types)
        types.push_back({{"name", type.name}, {"pattern", type.pattern}, {"start_time", type.start_time},
                         {"end_time", type.end_time}, {"enabled", type.enabled}});
    nlohmann::json departments = nlohmann::json::array();
    nlohmann::json department_types = nlohmann::json::array();
    for (const auto &mapping : config.departments)
    {
        departments.push_back({{"department", mapping.department}, {"codes", mapping.codes}});
        if (!mapping.types)
            continue;
        int order = 0;
        for (const auto &type : *mapping.types)
            department_types.push_back({{"department", mapping.department}, {"name", type.name},
                                        {"pattern", type.pattern}, {"start_time", type.start_time},
                                        {"end_time", type.end_time}, {"enabled", type.enabled},
                                        {"sort_order", order++}});
    }
    const std::string legend_json = legend.dump();
    const std::string types_json = types.dump();
    const std::string departments_json = departments.dump();
    const std::string department_types_json = department_types.dump();

    exec_or_throw(conn_, "BEGIN", "replace_activity_import_config BEGIN");
    try
    {
        exec_or_throw(conn_, "DELETE FROM activity_import_department_codes", "replace_activity_import_config clear mappings");
        exec_or_throw(conn_, "DELETE FROM activity_import_legend", "replace_activity_import_config clear legend");
        exec_or_throw(conn_, "DELETE FROM activity_import_types", "replace_activity_import_config clear types");
        exec_or_throw(conn_, "DELETE FROM activity_import_department_types",
                      "replace_activity_import_config clear department types");

        const char *legend_params[1] = {legend_json.c_str()};
        PQclear(query_or_throw(conn_,
                               "INSERT INTO activity_import_legend (code, label, sort_order) "
                               "SELECT e->>'code', COALESCE(e->>'label', ''), (ord - 1)::int "
                               "FROM jsonb_array_elements($1::jsonb) WITH ORDINALITY AS t(e, ord)",
                               1, legend_params, "replace_activity_import_config legend"));

        const char *type_params[1] = {types_json.c_str()};
        PQclear(query_or_throw(conn_,
                               "INSERT INTO activity_import_types (name, pattern, start_time, end_time, enabled, sort_order) "
                               "SELECT e->>'name', e->>'pattern', e->>'start_time', e->>'end_time', "
                               "       (e->>'enabled')::boolean, (ord - 1)::int "
                               "FROM jsonb_array_elements($1::jsonb) WITH ORDINALITY AS t(e, ord)",
                               1, type_params, "replace_activity_import_config types"));

        const char *department_params[1] = {departments_json.c_str()};
        PQclear(query_or_throw(conn_,
                               "INSERT INTO activity_import_department_codes (department, code) "
                               "SELECT d->>'department', c "
                               "FROM jsonb_array_elements($1::jsonb) AS d, jsonb_array_elements_text(d->'codes') AS c "
                               "ON CONFLICT DO NOTHING",
                               1, department_params, "replace_activity_import_config departments"));

        const char *department_type_params[1] = {department_types_json.c_str()};
        PQclear(query_or_throw(conn_,
                               "INSERT INTO activity_import_department_types "
                               "(department, name, pattern, start_time, end_time, enabled, sort_order) "
                               "SELECT e->>'department', e->>'name', e->>'pattern', e->>'start_time', e->>'end_time', "
                               "       (e->>'enabled')::boolean, (e->>'sort_order')::int "
                               "FROM jsonb_array_elements($1::jsonb) AS t(e)",
                               1, department_type_params, "replace_activity_import_config department types"));
        exec_or_throw(conn_, "COMMIT", "replace_activity_import_config COMMIT");
    }
    catch (...)
    {
        PQclear(PQexec(conn_, "ROLLBACK"));
        throw;
    }
}

std::vector<bool> Database::find_activity_import_duplicates(const std::vector<ActivityImportItem> &items)
{
    ensure_connected();
    std::vector<bool> out(items.size(), false);
    if (items.empty())
        return out;
    const std::string json = items_param(items);
    const char *params[1] = {json.c_str()};
    PGresult *r = query_or_throw(conn_,
                                 "SELECT (ord - 1)::int FROM jsonb_array_elements($1::jsonb) WITH ORDINALITY AS t(e, ord) "
                                 "WHERE EXISTS (SELECT 1 FROM activities a "
                                 "  WHERE a.deleted_at IS NULL AND EXISTS ("
                                 "    SELECT 1 FROM ("
                                 "      SELECT a.department AS department WHERE a.department IS NOT NULL "
                                 "      UNION SELECT l.department FROM activity_department_links l WHERE l.activity_id = a.id"
                                 "    ) membership WHERE membership.department = e->>'department') "
                                 "    AND a.date = (e->>'date')::date "
                                 "    AND lower(btrim(a.title)) = lower(btrim(e->>'title')))",
                                 1, params, "find_activity_import_duplicates");
    for (int i = 0; i < PQntuples(r); ++i)
    {
        int index = std::atoi(PQgetvalue(r, i, 0));
        if (index >= 0 && static_cast<std::size_t>(index) < out.size())
            out[index] = true;
    }
    PQclear(r);
    return out;
}

Database::ActivityImportCreateResult Database::create_activity_import(const std::string &file_name,
                                                                      const std::string &user_id,
                                                                      const std::string &user_name,
                                                                      const std::vector<ActivityImportItem> &items,
                                                                      bool publish_events,
                                                                      const std::map<std::string, EventTemplate> &default_event_templates)
{
    ensure_connected();
    ActivityImportCreateResult result;
    const std::string json = items_param(items);

    exec_or_throw(conn_, "BEGIN", "create_activity_import BEGIN");
    try
    {
        // Serialize imports so two simultaneous uploads cannot both create the same activity.
        exec_or_throw(conn_, "SELECT pg_advisory_xact_lock(hashtext('dpw_activity_import'))",
                      "create_activity_import lock");

        const char *batch_params[4] = {file_name.c_str(), user_id.empty() ? nullptr : user_id.c_str(),
                                       user_name.c_str(), publish_events ? "true" : "false"};
        PGresult *r = query_or_throw(conn_,
                                     "INSERT INTO activity_import_batches (file_name, created_by, created_by_name, publish_events) "
                                     "VALUES ($1, (SELECT id FROM users WHERE id::text = $2), $3, $4::boolean) RETURNING id",
                                     4, batch_params, "create_activity_import batch");
        result.batch_id = PQgetvalue(r, 0, 0);
        PQclear(r);

        std::string insert_sql =
            "WITH items AS ("
            "  SELECT e->>'title' AS title, (e->>'date')::date AS date, e->>'start_time' AS start_time, "
            "         e->>'end_time' AS end_time, e->>'department' AS department, ord "
            "  FROM jsonb_array_elements($2::jsonb) WITH ORDINALITY AS t(e, ord)"
            ") "
            "INSERT INTO activities (title, date, start_time, end_time, goal, location, department, import_batch_id) "
            "SELECT i.title, i.date, i.start_time, i.end_time, '', '', i.department, $1::uuid FROM items i "
            "WHERE NOT EXISTS (SELECT 1 FROM activities a WHERE a.deleted_at IS NULL "
            "  AND EXISTS (SELECT 1 FROM ("
            "    SELECT a.department AS department WHERE a.department IS NOT NULL "
            "    UNION SELECT l.department FROM activity_department_links l WHERE l.activity_id = a.id"
            "  ) membership WHERE membership.department = i.department) AND a.date = i.date "
            "  AND lower(btrim(a.title)) = lower(btrim(i.title))) "
            "ORDER BY i.ord "
            "RETURNING ";
        insert_sql += kActivityColumns;
        const char *insert_params[2] = {result.batch_id.c_str(), json.c_str()};
        r = query_or_throw(conn_, insert_sql.c_str(), 2, insert_params, "create_activity_import activities");
        for (int i = 0; i < PQntuples(r); ++i)
            result.created.push_back(row_to_activity(r, i));
        PQclear(r);

        if (result.created.empty())
        {
            // Nothing new: keep no empty batch in the import history.
            exec_or_throw(conn_, "ROLLBACK", "create_activity_import ROLLBACK");
            result.batch_id.clear();
            result.skipped = static_cast<int>(items.size());
            return result;
        }

        if (publish_events)
        {
            for (const auto &activity : result.created)
            {
                std::string title = activity.title;
                std::string body;
                auto tpl = default_event_templates.find(
                    activity.departments.size() == 1 ? activity.departments.front() : "");
                if (tpl != default_event_templates.end())
                {
                    title = render_import_event_title(tpl->second.title, activity);
                    body = render_import_event_body(tpl->second.body, activity);
                }
                const char *pub_params[4] = {activity.id.c_str(), user_id.empty() ? nullptr : user_id.c_str(),
                                             title.c_str(), body.c_str()};
                PQclear(query_or_throw(conn_,
                                       "INSERT INTO event_publications (activity_id, published_by, title, body_html) "
                                       "VALUES ($1::uuid, (SELECT id FROM users WHERE id::text = $2), $3, $4)",
                                       4, pub_params, "create_activity_import publication"));
            }
        }

        const std::string count = std::to_string(result.created.size());
        const char *count_params[2] = {result.batch_id.c_str(), count.c_str()};
        PQclear(query_or_throw(conn_,
                               "UPDATE activity_import_batches SET activity_count = $2::int WHERE id = $1::uuid",
                               2, count_params, "create_activity_import count"));
        exec_or_throw(conn_, "COMMIT", "create_activity_import COMMIT");
    }
    catch (...)
    {
        PQclear(PQexec(conn_, "ROLLBACK"));
        throw;
    }
    result.skipped = static_cast<int>(items.size() - result.created.size());
    return result;
}

std::vector<ActivityImportBatch> Database::list_activity_import_batches(int limit, int undo_days)
{
    ensure_connected();
    const std::string limit_text = std::to_string(limit);
    const std::string days_text = std::to_string(undo_days);
    const char *params[2] = {limit_text.c_str(), days_text.c_str()};
    std::string sql =
        std::string("SELECT b.id, b.file_name, b.created_by_name, b.activity_count, "
                    "  (SELECT count(*) FROM activities a WHERE a.import_batch_id = b.id) AS remaining_count, "
                    "  (SELECT count(*) FROM activities a WHERE a.import_batch_id = b.id "
                    "     AND (a.updated_at > a.created_at OR a.deleted_at IS NOT NULL)) AS modified_count, "
                    "  to_char(b.created_at AT TIME ZONE 'UTC', ") + kIsoTimestamp + "), "
                    "  to_char((b.created_at + make_interval(days => $2::int)) AT TIME ZONE 'UTC', " + kIsoTimestamp + "), "
                    "  (b.undone_at IS NULL AND b.created_at + make_interval(days => $2::int) > NOW()) AS can_undo, "
                    "  to_char(b.undone_at AT TIME ZONE 'UTC', " + kIsoTimestamp + "), "
                    "  b.undone_by_name, b.undone_count, b.publish_events, "
                    "  (SELECT count(*) FROM event_publications p JOIN activities a ON a.id = p.activity_id "
                    "     WHERE a.import_batch_id = b.id) AS publication_count, "
                    "  (SELECT count(*) FROM event_publications p JOIN activities a ON a.id = p.activity_id "
                    "     WHERE a.import_batch_id = b.id AND COALESCE(p.wp_event_id, '') <> '') AS published_count, "
                    "  (b.wp_sync_started_at IS NOT NULL AND b.wp_sync_finished_at IS NULL "
                    "     AND b.wp_sync_started_at > NOW() - INTERVAL '1 hour') AS sync_running, "
                    "  to_char(b.wp_sync_finished_at AT TIME ZONE 'UTC', " + kIsoTimestamp + "), "
                    "  cardinality(b.wp_pending_deletions) "
                    "FROM activity_import_batches b ORDER BY b.created_at DESC LIMIT $1::int";
    PGresult *r = query_or_throw(conn_, sql.c_str(), 2, params, "list_activity_import_batches");
    std::vector<ActivityImportBatch> out;
    for (int i = 0; i < PQntuples(r); ++i)
    {
        ActivityImportBatch batch;
        batch.id = value_or_empty(r, i, 0);
        batch.file_name = value_or_empty(r, i, 1);
        batch.created_by_name = value_or_empty(r, i, 2);
        batch.activity_count = std::atoi(PQgetvalue(r, i, 3));
        batch.remaining_count = std::atoi(PQgetvalue(r, i, 4));
        batch.modified_count = std::atoi(PQgetvalue(r, i, 5));
        batch.created_at = value_or_empty(r, i, 6);
        batch.undo_until = value_or_empty(r, i, 7);
        batch.can_undo = value_or_empty(r, i, 8) == "t";
        if (!PQgetisnull(r, i, 9))
            batch.undone_at = value_or_empty(r, i, 9);
        if (!PQgetisnull(r, i, 10))
            batch.undone_by_name = value_or_empty(r, i, 10);
        if (!PQgetisnull(r, i, 11))
            batch.undone_count = std::atoi(PQgetvalue(r, i, 11));
        batch.publish_events = value_or_empty(r, i, 12) == "t";
        batch.publication_count = std::atoi(PQgetvalue(r, i, 13));
        batch.published_count = std::atoi(PQgetvalue(r, i, 14));
        batch.website_sync_running = value_or_empty(r, i, 15) == "t";
        if (!PQgetisnull(r, i, 16))
            batch.website_sync_finished_at = value_or_empty(r, i, 16);
        batch.pending_website_deletions = std::atoi(PQgetvalue(r, i, 17));
        out.push_back(batch);
    }
    PQclear(r);
    return out;
}

Database::ActivityImportUndoResult Database::undo_activity_import(const std::string &batch_id,
                                                                  const std::string &user_name,
                                                                  int undo_days)
{
    ensure_connected();
    ActivityImportUndoResult result;
    const std::string days_text = std::to_string(undo_days);

    exec_or_throw(conn_, "BEGIN", "undo_activity_import BEGIN");
    try
    {
        const char *batch_params[2] = {batch_id.c_str(), days_text.c_str()};
        PGresult *r = query_or_throw(conn_,
                                     "SELECT undone_at IS NOT NULL, "
                                     "       created_at + make_interval(days => $2::int) <= NOW() "
                                     "FROM activity_import_batches WHERE id::text = $1 FOR UPDATE",
                                     2, batch_params, "undo_activity_import batch");
        if (PQntuples(r) == 0)
            result.status = ActivityImportUndoStatus::NotFound;
        else if (value_or_empty(r, 0, 0) == "t")
            result.status = ActivityImportUndoStatus::AlreadyUndone;
        else if (value_or_empty(r, 0, 1) == "t")
            result.status = ActivityImportUndoStatus::Expired;
        else
            result.status = ActivityImportUndoStatus::Undone;
        PQclear(r);

        if (result.status != ActivityImportUndoStatus::Undone)
        {
            exec_or_throw(conn_, "ROLLBACK", "undo_activity_import ROLLBACK");
            return result;
        }

        // Remember the website events of these activities; they are removed in the background.
        // Lock the publications first so a running website sync cannot store a new event ID
        // after it was collected here; it then finds the publication gone and removes the event.
        const char *wp_params[1] = {batch_id.c_str()};
        PQclear(query_or_throw(conn_,
                               "SELECT 1 FROM event_publications p JOIN activities a ON a.id = p.activity_id "
                               "WHERE a.import_batch_id = $1::uuid FOR UPDATE OF p",
                               1, wp_params, "undo_activity_import lock publications"));
        PQclear(query_or_throw(conn_,
                               "UPDATE activity_import_batches b SET wp_pending_deletions = "
                               "  b.wp_pending_deletions || ARRAY(SELECT p.wp_event_id FROM event_publications p "
                               "    JOIN activities a ON a.id = p.activity_id "
                               "    WHERE a.import_batch_id = b.id AND COALESCE(p.wp_event_id, '') <> '') "
                               "WHERE b.id = $1::uuid",
                               1, wp_params, "undo_activity_import website events"));

        std::string delete_sql = "DELETE FROM activities WHERE import_batch_id = $1::uuid RETURNING ";
        delete_sql += kActivityColumns;
        const char *delete_params[1] = {batch_id.c_str()};
        r = query_or_throw(conn_, delete_sql.c_str(), 1, delete_params, "undo_activity_import delete");
        for (int i = 0; i < PQntuples(r); ++i)
            result.deleted.push_back(row_to_activity(r, i));
        PQclear(r);

        const std::string count = std::to_string(result.deleted.size());
        const char *update_params[3] = {batch_id.c_str(), user_name.c_str(), count.c_str()};
        PQclear(query_or_throw(conn_,
                               "UPDATE activity_import_batches "
                               "SET undone_at = NOW(), undone_by_name = $2, undone_count = $3::int "
                               "WHERE id = $1::uuid",
                               3, update_params, "undo_activity_import mark"));
        exec_or_throw(conn_, "COMMIT", "undo_activity_import COMMIT");
    }
    catch (...)
    {
        PQclear(PQexec(conn_, "ROLLBACK"));
        throw;
    }
    return result;
}

std::map<std::string, EventTemplate> Database::default_event_templates()
{
    std::map<std::string, EventTemplate> out;
    for (auto &tpl : list_event_templates())
        if (tpl.is_default)
            out[tpl.department] = tpl;
    return out;
}

std::vector<ActivityImportPendingEvent> Database::list_activity_import_pending_events(const std::string &batch_id)
{
    ensure_connected();
    const char *params[1] = {batch_id.c_str()};
    PGresult *r = query_or_throw(conn_,
                                 "SELECT a.id, p.title, p.body_html, a.date::text, a.start_time, a.end_time, "
                                 "       a.location, COALESCE(a.department, '') "
                                 "FROM event_publications p JOIN activities a ON a.id = p.activity_id "
                                 "WHERE a.import_batch_id::text = $1 AND a.deleted_at IS NULL "
                                 "  AND COALESCE(p.wp_event_id, '') = '' "
                                 "ORDER BY a.date, a.start_time, a.department",
                                 1, params, "list_activity_import_pending_events");
    std::vector<ActivityImportPendingEvent> out;
    for (int i = 0; i < PQntuples(r); ++i)
        out.push_back({value_or_empty(r, i, 0), value_or_empty(r, i, 1), value_or_empty(r, i, 2),
                       value_or_empty(r, i, 3), value_or_empty(r, i, 4), value_or_empty(r, i, 5),
                       value_or_empty(r, i, 6), value_or_empty(r, i, 7)});
    PQclear(r);
    return out;
}

std::vector<std::string> Database::list_activity_import_pending_deletions(const std::string &batch_id)
{
    ensure_connected();
    const char *params[1] = {batch_id.c_str()};
    PGresult *r = query_or_throw(conn_,
                                 "SELECT unnest(wp_pending_deletions) FROM activity_import_batches WHERE id::text = $1",
                                 1, params, "list_activity_import_pending_deletions");
    std::vector<std::string> out;
    for (int i = 0; i < PQntuples(r); ++i)
        out.push_back(value_or_empty(r, i, 0));
    PQclear(r);
    return out;
}

void Database::remove_activity_import_pending_deletion(const std::string &batch_id, const std::string &wp_event_id)
{
    ensure_connected();
    const char *params[2] = {batch_id.c_str(), wp_event_id.c_str()};
    PQclear(query_or_throw(conn_,
                           "UPDATE activity_import_batches SET wp_pending_deletions = array_remove(wp_pending_deletions, $2) "
                           "WHERE id::text = $1",
                           2, params, "remove_activity_import_pending_deletion"));
}

void Database::add_activity_import_pending_deletion(const std::string &batch_id, const std::string &wp_event_id)
{
    ensure_connected();
    const char *params[2] = {batch_id.c_str(), wp_event_id.c_str()};
    PQclear(query_or_throw(conn_,
                           "UPDATE activity_import_batches SET wp_pending_deletions = "
                           "  array_append(array_remove(wp_pending_deletions, $2), $2) WHERE id::text = $1",
                           2, params, "add_activity_import_pending_deletion"));
}

void Database::mark_activity_import_website_sync(const std::string &batch_id, bool finished)
{
    ensure_connected();
    const char *params[1] = {batch_id.c_str()};
    PQclear(query_or_throw(conn_,
                           finished
                               ? "UPDATE activity_import_batches SET wp_sync_finished_at = NOW() WHERE id::text = $1"
                               : "UPDATE activity_import_batches SET wp_sync_started_at = NOW(), wp_sync_finished_at = NULL "
                                 "WHERE id::text = $1",
                           1, params, "mark_activity_import_website_sync"));
}

bool Database::activity_import_batch_exists(const std::string &batch_id)
{
    ensure_connected();
    const char *params[1] = {batch_id.c_str()};
    PGresult *r = query_or_throw(conn_, "SELECT 1 FROM activity_import_batches WHERE id::text = $1",
                                 1, params, "activity_import_batch_exists");
    bool exists = PQntuples(r) > 0;
    PQclear(r);
    return exists;
}
