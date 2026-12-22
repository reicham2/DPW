#include "db/database.hpp"
#include "json.hpp"
#include "utils/program_images.hpp"

#include <algorithm>
#include <cstdlib>
#include <regex>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

// Camp planning data access. Responses are assembled as JSON in SQL so the
// nested camp document needs no intermediate structs.

namespace
{
    using Params = std::vector<std::optional<std::string>>;

    PGresult *exec(PGconn *conn, const std::string &sql, const Params &params)
    {
        std::vector<const char *> values;
        values.reserve(params.size());
        for (const auto &p : params)
            values.push_back(p ? p->c_str() : nullptr);
        return PQexecParams(conn, sql.c_str(), static_cast<int>(values.size()), nullptr,
                            values.empty() ? nullptr : values.data(), nullptr, nullptr, 0);
    }

    // Throws CampConstraintError for integrity violations (SQLSTATE class 23, invalid
    // input 22) so handlers can answer 400; everything else is an internal error.
    void check(PGresult *res, ExecStatusType expected, const char *context)
    {
        if (PQresultStatus(res) == expected)
            return;
        std::string error = PQresultErrorMessage(res);
        const char *state = PQresultErrorField(res, PG_DIAG_SQLSTATE);
        std::string sqlstate = state ? state : "";
        PQclear(res);
        if (sqlstate.rfind("23", 0) == 0 || sqlstate.rfind("22", 0) == 0)
            throw CampConstraintError(std::string(context) + ": " + error);
        throw std::runtime_error(std::string(context) + ": " + error);
    }

    nlohmann::json first_json(PGresult *res)
    {
        if (PQntuples(res) == 0 || PQgetisnull(res, 0, 0))
        {
            PQclear(res);
            return nullptr;
        }
        auto out = nlohmann::json::parse(PQgetvalue(res, 0, 0), nullptr, false);
        PQclear(res);
        return out.is_discarded() ? nlohmann::json(nullptr) : out;
    }

    std::optional<std::string> param_of(const nlohmann::json &v)
    {
        if (v.is_null())
            return std::nullopt;
        if (v.is_string())
            return v.get<std::string>();
        if (v.is_boolean())
            return v.get<bool>() ? "true" : "false";
        return v.dump();
    }

    const std::unordered_set<std::string> &camp_tables()
    {
        static const std::unordered_set<std::string> tables = {
            "camps", "camp_periods", "camp_categories", "camp_progress_labels", "camp_activities",
            "camp_schedule_entries", "camp_material_lists", "camp_material_items", "camp_posts"};
        return tables;
    }

    void require_identifiers(const std::string &table, const nlohmann::json &fields)
    {
        static const std::regex ident("^[a-z_]{1,40}$");
        if (!camp_tables().count(table))
            throw std::runtime_error("camp table not allowed: " + table);
        for (auto it = fields.begin(); it != fields.end(); ++it)
            if (!std::regex_match(it.key(), ident))
                throw std::runtime_error("camp column not allowed");
    }

    bool touches_updated_at(const std::string &table)
    {
        return table == "camps" || table == "camp_activities" || table == "camp_posts";
    }

    std::string pg_array(const std::vector<std::string> &ids)
    {
        std::string out = "{";
        for (size_t i = 0; i < ids.size(); ++i)
        {
            if (i)
                out += ",";
            out += "\"" + ids[i] + "\"";
        }
        return out + "}";
    }
} // namespace

nlohmann::json Database::list_camps_for_user(const std::string &user_id,
                                             const std::optional<std::string> &department, bool admin)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT COALESCE(json_agg(x ORDER BY x.start_date NULLS LAST, x.title), '[]'::json)::text FROM ("
        "  SELECT c.id, c.title, c.short_title, c.motto, c.department, m.role AS member_role,"
        "    (SELECT MIN(p.start_date) FROM camp_periods p WHERE p.camp_id = c.id) AS start_date,"
        "    (SELECT MAX(p.end_date) FROM camp_periods p WHERE p.camp_id = c.id) AS end_date"
        "  FROM camps c LEFT JOIN camp_members m ON m.camp_id = c.id AND m.user_id = $1::uuid"
        "  WHERE $3::boolean OR m.user_id IS NOT NULL OR (c.department IS NOT NULL AND c.department = $2)"
        ") x",
        {user_id, department, admin ? "true" : "false"});
    check(res, PGRES_TUPLES_OK, "list_camps_for_user");
    auto out = first_json(res);
    return out.is_array() ? out : nlohmann::json::array();
}

Database::CampAccessRow Database::get_camp_access(const std::string &camp_id, const std::string &user_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT m.role, c.department FROM camps c "
        "LEFT JOIN camp_members m ON m.camp_id = c.id AND m.user_id = $2::uuid WHERE c.id = $1::uuid",
        {camp_id, user_id});
    check(res, PGRES_TUPLES_OK, "get_camp_access");
    CampAccessRow row;
    if (PQntuples(res) > 0)
    {
        row.exists = true;
        if (!PQgetisnull(res, 0, 0))
            row.member_role = PQgetvalue(res, 0, 0);
        if (!PQgetisnull(res, 0, 1))
            row.department = PQgetvalue(res, 0, 1);
    }
    PQclear(res);
    return row;
}

nlohmann::json Database::get_camp_full(const std::string &camp_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT json_build_object("
        " 'camp', (SELECT to_jsonb(c) FROM camps c WHERE c.id = $1::uuid),"
        " 'members', COALESCE((SELECT json_agg(json_build_object('user_id', m.user_id, 'role', m.role,"
        "     'display_name', u.display_name, 'email', u.email, 'department', u.department,"
        "     'avatar_color', u.avatar_color) ORDER BY u.display_name)"
        "   FROM camp_members m JOIN users u ON u.id = m.user_id WHERE m.camp_id = $1::uuid), '[]'::json),"
        " 'periods', COALESCE((SELECT json_agg(to_jsonb(p) ORDER BY p.start_date)"
        "   FROM camp_periods p WHERE p.camp_id = $1::uuid), '[]'::json),"
        " 'categories', COALESCE((SELECT json_agg(to_jsonb(k) ORDER BY k.position, k.short)"
        "   FROM camp_categories k WHERE k.camp_id = $1::uuid), '[]'::json),"
        " 'progress_labels', COALESCE((SELECT json_agg(to_jsonb(l) ORDER BY l.position, l.title)"
        "   FROM camp_progress_labels l WHERE l.camp_id = $1::uuid), '[]'::json),"
        " 'activities', COALESCE((SELECT json_agg(to_jsonb(a) || jsonb_build_object('responsible_ids',"
        "     COALESCE((SELECT jsonb_agg(r.user_id) FROM camp_activity_responsibles r WHERE r.activity_id = a.id), '[]'::jsonb))"
        "     ORDER BY a.created_at) FROM camp_activities a WHERE a.camp_id = $1::uuid), '[]'::json),"
        " 'schedule_entries', COALESCE((SELECT json_agg(to_jsonb(s) ORDER BY s.start_offset)"
        "   FROM camp_schedule_entries s WHERE s.camp_id = $1::uuid), '[]'::json),"
        " 'day_responsibles', COALESCE((SELECT json_agg(to_jsonb(d))"
        "   FROM camp_day_responsibles d JOIN camp_periods p ON p.id = d.period_id WHERE p.camp_id = $1::uuid), '[]'::json),"
        " 'material_lists', COALESCE((SELECT json_agg(to_jsonb(ml) ORDER BY ml.name)"
        "   FROM camp_material_lists ml WHERE ml.camp_id = $1::uuid), '[]'::json),"
        " 'material_items', COALESCE((SELECT json_agg(to_jsonb(mi) ORDER BY mi.created_at)"
        "   FROM camp_material_items mi WHERE mi.camp_id = $1::uuid), '[]'::json),"
        " 'posts', COALESCE((SELECT json_agg(to_jsonb(po) || jsonb_build_object("
        "     'author_name', (SELECT u.display_name FROM users u WHERE u.id = po.created_by),"
        "     'images', COALESCE((SELECT jsonb_agg(jsonb_build_object('id', i.id, 'filename', i.filename)"
        "       ORDER BY i.created_at) FROM camp_post_images i WHERE i.post_id = po.id), '[]'::jsonb))"
        "     ORDER BY po.created_at) FROM camp_posts po WHERE po.camp_id = $1::uuid), '[]'::json)"
        ")::text",
        {camp_id});
    check(res, PGRES_TUPLES_OK, "get_camp_full");
    return first_json(res);
}

std::string Database::create_camp(const std::string &title, const std::string &short_title,
                                  const std::string &motto, const std::optional<std::string> &department,
                                  const std::string &creator_id, const std::string &period_description,
                                  const std::string &start_date, const std::string &end_date)
{
    ensure_connected();
    // One statement, so the camp and its defaults are created atomically.
    PGresult *res = exec(conn_,
        "WITH c AS (INSERT INTO camps (title, short_title, motto, department, created_by)"
        "  VALUES ($1, $2, $3, $4, $5::uuid) RETURNING id),"
        " m AS (INSERT INTO camp_members (camp_id, user_id, role) SELECT id, $5::uuid, 'manager' FROM c),"
        " p AS (INSERT INTO camp_periods (camp_id, description, start_date, end_date) SELECT id, $6, $7::date, $8::date FROM c),"
        " k AS (INSERT INTO camp_categories (camp_id, short, name, color, numbering_style, position)"
        "  SELECT c.id, v.s, v.n, v.col, v.ns, v.pos FROM c, (VALUES"
        "   ('ES', 'Essen', '#bdbdbd', '-', 0), ('LA', 'Lageraktivität', '#ff9800', 'A', 1),"
        "   ('LP', 'Lagerprogramm', '#90b7e4', '1', 2), ('LS', 'Lagersport', '#4caf50', '1', 3)) v(s, n, col, ns, pos)),"
        " l AS (INSERT INTO camp_progress_labels (camp_id, title, position)"
        "  SELECT c.id, v.t, v.pos FROM c, (VALUES ('In Planung', 0), ('Geplant', 1), ('Lagerleitung OK', 2)) v(t, pos)),"
        " ml AS (INSERT INTO camp_material_lists (camp_id, name)"
        "  SELECT c.id, v.n FROM c, (VALUES ('Packliste'), ('Einkauf')) v(n))"
        "SELECT id::text FROM c",
        {title, short_title, motto, department, creator_id, period_description, start_date, end_date});
    check(res, PGRES_TUPLES_OK, "create_camp");
    std::string id = PQntuples(res) > 0 ? PQgetvalue(res, 0, 0) : "";
    PQclear(res);
    if (id.empty())
        throw std::runtime_error("create_camp: no id returned");
    return id;
}

bool Database::delete_camp(const std::string &camp_id)
{
    ensure_connected();
    PGresult *res = exec(conn_, "DELETE FROM camps WHERE id = $1::uuid", {camp_id});
    check(res, PGRES_COMMAND_OK, "delete_camp");
    bool ok = std::string(PQcmdTuples(res)) != "0";
    PQclear(res);
    return ok;
}

nlohmann::json Database::camp_insert(const std::string &table, const std::string &camp_id,
                                     const nlohmann::json &fields)
{
    require_identifiers(table, fields);
    ensure_connected();
    std::string cols = "camp_id", vals = "$1::uuid";
    Params params{camp_id};
    for (auto it = fields.begin(); it != fields.end(); ++it)
    {
        params.push_back(param_of(it.value()));
        cols += ", " + it.key();
        vals += ", $" + std::to_string(params.size());
    }
    PGresult *res = exec(conn_, "INSERT INTO " + table + " AS t (" + cols + ") VALUES (" + vals +
                                    ") RETURNING to_jsonb(t)::text",
                         params);
    check(res, PGRES_TUPLES_OK, "camp_insert");
    return first_json(res);
}

nlohmann::json Database::camp_update(const std::string &table, const std::string &camp_id,
                                     const std::string &id, const nlohmann::json &fields)
{
    require_identifiers(table, fields);
    if (fields.empty())
        return camp_get_row(table, camp_id, id);
    ensure_connected();
    Params params{id, camp_id};
    std::string sets;
    for (auto it = fields.begin(); it != fields.end(); ++it)
    {
        params.push_back(param_of(it.value()));
        if (!sets.empty())
            sets += ", ";
        sets += it.key() + " = $" + std::to_string(params.size());
    }
    if (touches_updated_at(table))
        sets += ", updated_at = NOW()";
    const std::string where = table == "camps" ? "t.id = $1::uuid AND t.id = $2::uuid"
                                               : "t.id = $1::uuid AND t.camp_id = $2::uuid";
    PGresult *res = exec(conn_, "UPDATE " + table + " AS t SET " + sets + " WHERE " + where +
                                    " RETURNING to_jsonb(t)::text",
                         params);
    check(res, PGRES_TUPLES_OK, "camp_update");
    return first_json(res);
}

nlohmann::json Database::camp_get_row(const std::string &table, const std::string &camp_id, const std::string &id)
{
    require_identifiers(table, nlohmann::json::object());
    ensure_connected();
    const std::string where = table == "camps" ? "t.id = $1::uuid AND t.id = $2::uuid"
                                               : "t.id = $1::uuid AND t.camp_id = $2::uuid";
    PGresult *res = exec(conn_, "SELECT to_jsonb(t)::text FROM " + table + " t WHERE " + where, {id, camp_id});
    check(res, PGRES_TUPLES_OK, "camp_get_row");
    return first_json(res);
}

bool Database::camp_delete(const std::string &table, const std::string &camp_id, const std::string &id)
{
    require_identifiers(table, nlohmann::json::object());
    ensure_connected();
    PGresult *res = exec(conn_, "DELETE FROM " + table + " WHERE id = $1::uuid AND camp_id = $2::uuid", {id, camp_id});
    check(res, PGRES_COMMAND_OK, "camp_delete");
    bool ok = std::string(PQcmdTuples(res)) != "0";
    PQclear(res);
    return ok;
}

void Database::set_camp_activity_responsibles(const std::string &camp_id, const std::string &activity_id,
                                              const std::vector<std::string> &user_ids)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        // Keep rows that stay (a CTE delete and the insert share one snapshot, so
        // deleting and re-inserting the same row would lose it).
        "WITH d AS (DELETE FROM camp_activity_responsibles WHERE activity_id = $2::uuid AND user_id <> ALL($3::uuid[])"
        "  AND EXISTS (SELECT 1 FROM camp_activities a WHERE a.id = $2::uuid AND a.camp_id = $1::uuid))"
        "INSERT INTO camp_activity_responsibles (activity_id, user_id)"
        " SELECT $2::uuid, m.user_id FROM camp_members m"
        " WHERE m.camp_id = $1::uuid AND m.user_id = ANY($3::uuid[])"
        "  AND EXISTS (SELECT 1 FROM camp_activities a WHERE a.id = $2::uuid AND a.camp_id = $1::uuid)"
        " ON CONFLICT DO NOTHING",
        {camp_id, activity_id, pg_array(user_ids)});
    check(res, PGRES_COMMAND_OK, "set_camp_activity_responsibles");
    PQclear(res);
}

void Database::set_camp_day_responsibles(const std::string &camp_id, const std::string &period_id, int day_offset,
                                         const std::vector<std::string> &user_ids)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "WITH d AS (DELETE FROM camp_day_responsibles WHERE period_id = $2::uuid AND day_offset = $3::int AND user_id <> ALL($4::uuid[])"
        "  AND EXISTS (SELECT 1 FROM camp_periods p WHERE p.id = $2::uuid AND p.camp_id = $1::uuid))"
        "INSERT INTO camp_day_responsibles (period_id, day_offset, user_id)"
        " SELECT $2::uuid, $3::int, m.user_id FROM camp_members m"
        " WHERE m.camp_id = $1::uuid AND m.user_id = ANY($4::uuid[])"
        "  AND EXISTS (SELECT 1 FROM camp_periods p WHERE p.id = $2::uuid AND p.camp_id = $1::uuid)"
        " ON CONFLICT DO NOTHING",
        {camp_id, period_id, std::to_string(day_offset), pg_array(user_ids)});
    check(res, PGRES_COMMAND_OK, "set_camp_day_responsibles");
    PQclear(res);
}

int Database::add_camp_department_members(const std::string &camp_id, const std::string &department,
                                          const std::string &role)
{
    ensure_connected();
    PGresult *res = exec(conn_, "SELECT 1 FROM departments WHERE name = $1", {department});
    check(res, PGRES_TUPLES_OK, "add_camp_department_members");
    const bool exists = PQntuples(res) > 0;
    PQclear(res);
    if (!exists)
        return -1;
    res = exec(conn_,
        "INSERT INTO camp_members (camp_id, user_id, role)"
        " SELECT $1::uuid, u.id, $3 FROM users u WHERE u.department = $2"
        " ON CONFLICT (camp_id, user_id) DO NOTHING",
        {camp_id, department, role});
    check(res, PGRES_COMMAND_OK, "add_camp_department_members");
    const int added = std::atoi(PQcmdTuples(res));
    PQclear(res);
    return added;
}

bool Database::upsert_camp_member(const std::string &camp_id, const std::string &user_id, const std::string &role)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "INSERT INTO camp_members (camp_id, user_id, role)"
        " SELECT $1::uuid, u.id, $3 FROM users u WHERE u.id = $2::uuid"
        " ON CONFLICT (camp_id, user_id) DO UPDATE SET role = EXCLUDED.role",
        {camp_id, user_id, role});
    check(res, PGRES_COMMAND_OK, "upsert_camp_member");
    bool ok = std::string(PQcmdTuples(res)) != "0";
    PQclear(res);
    return ok;
}

bool Database::delete_camp_member(const std::string &camp_id, const std::string &user_id)
{
    ensure_connected();
    // Responsibilities of a removed member go with them.
    PGresult *res = exec(conn_,
        "WITH a AS (DELETE FROM camp_activity_responsibles r USING camp_activities a"
        "   WHERE r.activity_id = a.id AND a.camp_id = $1::uuid AND r.user_id = $2::uuid),"
        " d AS (DELETE FROM camp_day_responsibles r USING camp_periods p"
        "   WHERE r.period_id = p.id AND p.camp_id = $1::uuid AND r.user_id = $2::uuid)"
        "DELETE FROM camp_members WHERE camp_id = $1::uuid AND user_id = $2::uuid",
        {camp_id, user_id});
    check(res, PGRES_COMMAND_OK, "delete_camp_member");
    bool ok = std::string(PQcmdTuples(res)) != "0";
    PQclear(res);
    return ok;
}

std::optional<std::string> Database::get_camp_member_role(const std::string &camp_id, const std::string &user_id)
{
    ensure_connected();
    PGresult *res = exec(conn_, "SELECT role FROM camp_members WHERE camp_id = $1::uuid AND user_id = $2::uuid",
                         {camp_id, user_id});
    check(res, PGRES_TUPLES_OK, "get_camp_member_role");
    std::optional<std::string> out;
    if (PQntuples(res) > 0)
        out = PQgetvalue(res, 0, 0);
    PQclear(res);
    return out;
}

int Database::count_camp_managers(const std::string &camp_id)
{
    ensure_connected();
    PGresult *res = exec(conn_, "SELECT COUNT(*) FROM camp_members WHERE camp_id = $1::uuid AND role = 'manager'",
                         {camp_id});
    check(res, PGRES_TUPLES_OK, "count_camp_managers");
    int n = PQntuples(res) > 0 ? std::atoi(PQgetvalue(res, 0, 0)) : 0;
    PQclear(res);
    return n;
}

std::vector<std::string> Database::camp_audience_user_ids(const std::string &camp_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT m.user_id::text FROM camp_members m WHERE m.camp_id = $1::uuid"
        " UNION SELECT u.id::text FROM users u JOIN camps c ON c.id = $1::uuid"
        "  WHERE (c.department IS NOT NULL AND u.department = c.department) OR u.role = 'admin'",
        {camp_id});
    check(res, PGRES_TUPLES_OK, "camp_audience_user_ids");
    std::vector<std::string> ids;
    for (int i = 0; i < PQntuples(res); ++i)
        ids.emplace_back(PQgetvalue(res, i, 0));
    PQclear(res);
    return ids;
}

// ---- Lagerdraht images -----------------------------------------------------

std::optional<nlohmann::json> Database::add_camp_post_image(const std::string &camp_id, const std::string &post_id,
                                                           const std::string &filename,
                                                           const std::string &content_type,
                                                           const std::string &data_base64)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "INSERT INTO camp_post_images (camp_id, post_id, filename, content_type, data)"
        " SELECT $1::uuid, p.id, $3, $4, decode($5, 'base64') FROM camp_posts p"
        " WHERE p.id = $2::uuid AND p.camp_id = $1::uuid"
        " RETURNING json_build_object('id', id, 'filename', filename, 'post_id', post_id)::text",
        {camp_id, post_id, filename, content_type, data_base64});
    check(res, PGRES_TUPLES_OK, "add_camp_post_image");
    std::optional<nlohmann::json> out;
    if (PQntuples(res) > 0)
        out = nlohmann::json::parse(PQgetvalue(res, 0, 0));
    PQclear(res);
    return out;
}

int Database::count_camp_post_images(const std::string &camp_id, const std::string &post_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT COUNT(*) FROM camp_post_images WHERE camp_id = $1::uuid AND post_id = $2::uuid",
        {camp_id, post_id});
    check(res, PGRES_TUPLES_OK, "count_camp_post_images");
    const int n = std::atoi(PQgetvalue(res, 0, 0));
    PQclear(res);
    return n;
}

bool Database::camp_draht_exists(const std::string &camp_id, const std::string &period_id, long long day_offset,
                                 const std::string &except_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT 1 FROM camp_posts WHERE camp_id = $1::uuid AND period_id = $2::uuid AND day_offset = $3::int"
        " AND kind = 'draht' AND ($4 = '' OR id <> NULLIF($4, '')::uuid) LIMIT 1",
        {camp_id, period_id, std::to_string(day_offset), except_id});
    check(res, PGRES_TUPLES_OK, "camp_draht_exists");
    const bool found = PQntuples(res) > 0;
    PQclear(res);
    return found;
}

std::optional<ProgramImageData> Database::get_camp_post_image(const std::string &camp_id, const std::string &image_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT filename, content_type, encode(data, 'base64') FROM camp_post_images"
        " WHERE id = $1::uuid AND camp_id = $2::uuid",
        {image_id, camp_id});
    check(res, PGRES_TUPLES_OK, "get_camp_post_image");
    std::optional<ProgramImageData> out;
    if (PQntuples(res) > 0)
    {
        ProgramImageData img;
        img.filename = PQgetvalue(res, 0, 0);
        img.content_type = PQgetvalue(res, 0, 1);
        std::string b64 = PQgetvalue(res, 0, 2);
        b64.erase(std::remove_if(b64.begin(), b64.end(), [](char c) { return c == '\n' || c == '\r'; }), b64.end());
        if (!decode_program_image(b64, img.content_type, img.data))
            throw std::runtime_error("camp post image: invalid stored image");
        out = std::move(img);
    }
    PQclear(res);
    return out;
}

std::optional<nlohmann::json> Database::delete_camp_post_image(const std::string &camp_id, const std::string &image_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "DELETE FROM camp_post_images WHERE id = $1::uuid AND camp_id = $2::uuid"
        " RETURNING json_build_object('id', id, 'filename', filename, 'post_id', post_id)::text",
        {image_id, camp_id});
    check(res, PGRES_TUPLES_OK, "delete_camp_post_image");
    std::optional<nlohmann::json> out;
    if (PQntuples(res) > 0)
        out = nlohmann::json::parse(PQgetvalue(res, 0, 0));
    PQclear(res);
    return out;
}

std::optional<std::string> Database::camp_post_image_post_id(const std::string &camp_id, const std::string &image_id)
{
    ensure_connected();
    PGresult *res = exec(conn_, "SELECT post_id::text FROM camp_post_images WHERE id = $1::uuid AND camp_id = $2::uuid",
                         {image_id, camp_id});
    check(res, PGRES_TUPLES_OK, "camp_post_image_post_id");
    std::optional<std::string> out;
    if (PQntuples(res) > 0)
        out = PQgetvalue(res, 0, 0);
    PQclear(res);
    return out;
}

std::vector<Database::CampWpImage> Database::camp_post_images_for_wp(const std::string &post_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT id::text, filename, content_type, wp_media_id, wp_media_url FROM camp_post_images"
        " WHERE post_id = $1::uuid ORDER BY created_at",
        {post_id});
    check(res, PGRES_TUPLES_OK, "camp_post_images_for_wp");
    std::vector<CampWpImage> out;
    for (int i = 0; i < PQntuples(res); ++i)
        out.push_back({PQgetvalue(res, i, 0), PQgetvalue(res, i, 1), PQgetvalue(res, i, 2),
                       PQgetvalue(res, i, 3), PQgetvalue(res, i, 4)});
    PQclear(res);
    return out;
}

void Database::set_camp_post_image_wp(const std::string &image_id, const std::string &media_id, const std::string &url)
{
    ensure_connected();
    PGresult *res = exec(conn_, "UPDATE camp_post_images SET wp_media_id = $2, wp_media_url = $3 WHERE id = $1::uuid",
                         {image_id, media_id, url});
    check(res, PGRES_COMMAND_OK, "set_camp_post_image_wp");
    PQclear(res);
}

void Database::set_camp_post_wp(const std::string &post_id, const std::string &status, const std::string &error,
                                const std::string &wp_post_id, const std::string &link)
{
    ensure_connected();
    // Leaves updated_at alone: it tells whether the post changed since publishing.
    PGresult *res = exec(conn_,
        "UPDATE camp_posts SET wp_status = $2, wp_error = $3,"
        " wp_post_id = CASE WHEN $4 = '' THEN wp_post_id ELSE $4 END,"
        " wp_link = CASE WHEN $5 = '' THEN wp_link ELSE $5 END,"
        " wp_published_at = CASE WHEN $2 = 'published' THEN NOW() ELSE wp_published_at END"
        " WHERE id = $1::uuid",
        {post_id, status, error, wp_post_id, link});
    check(res, PGRES_COMMAND_OK, "set_camp_post_wp");
    PQclear(res);
}

void Database::clear_camp_post_wp(const std::string &post_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "UPDATE camp_posts SET wp_status = '', wp_error = '', wp_post_id = '', wp_link = '', wp_published_at = NULL,"
        " wp_publish_at = NULL"
        " WHERE id = $1::uuid",
        {post_id});
    check(res, PGRES_COMMAND_OK, "clear_camp_post_wp");
    PQclear(res);
}

bool Database::schedule_camp_post_wp(const std::string &post_id, const std::string &iso_time)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "UPDATE camp_posts SET wp_publish_at = $2::timestamptz"
        " WHERE id = $1::uuid AND $2::timestamptz > NOW() + INTERVAL '1 minute' RETURNING id",
        {post_id, iso_time});
    check(res, PGRES_TUPLES_OK, "schedule_camp_post_wp");
    const bool ok = PQntuples(res) > 0;
    PQclear(res);
    return ok;
}

void Database::unschedule_camp_post_wp(const std::string &post_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "UPDATE camp_posts SET wp_publish_at = NOW() WHERE id = $1::uuid AND wp_publish_at > NOW()",
        {post_id});
    check(res, PGRES_COMMAND_OK, "unschedule_camp_post_wp");
    PQclear(res);
}

std::optional<Database::CampWpDate> Database::camp_post_wp_date(const std::string &post_id)
{
    ensure_connected();
    PGresult *res = exec(conn_,
        "SELECT to_char(wp_publish_at AT TIME ZONE 'UTC', 'YYYY-MM-DD\"T\"HH24:MI:SS'), wp_publish_at > NOW()"
        " FROM camp_posts WHERE id = $1::uuid AND wp_publish_at IS NOT NULL",
        {post_id});
    check(res, PGRES_TUPLES_OK, "camp_post_wp_date");
    std::optional<CampWpDate> out;
    if (PQntuples(res) > 0)
        out = CampWpDate{PQgetvalue(res, 0, 0), std::string(PQgetvalue(res, 0, 1)) == "t"};
    PQclear(res);
    return out;
}
