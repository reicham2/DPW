#include "db/database.hpp"
#include <algorithm>
#include <stdexcept>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <cstdlib>
#include <memory>
#include <curl/curl.h>
#include "json.hpp"

// ---- Mail template helpers --------------------------------------------------

MailTemplate Database::row_to_mail_template(PGresult *res, int row)
{
    auto col = [&](const char *name) -> const char *
    {
        int c = PQfnumber(res, name);
        if (c < 0 || PQgetisnull(res, row, c))
            return nullptr;
        return PQgetvalue(res, row, c);
    };
    MailTemplate t;
    t.id = col("id") ? col("id") : "";
    t.name = col("name") ? col("name") : "";
    t.department = col("department") ? col("department") : "";
    t.subject = col("subject") ? col("subject") : "";
    t.body = col("body") ? col("body") : "";
    if (col("recipients"))
        t.recipients = parse_pg_array(col("recipients"));
    if (col("cc"))
        t.cc = parse_pg_array(col("cc"));
    t.is_default = col("is_default") && std::string(col("is_default")) == "t";
    t.created_at = col("created_at") ? col("created_at") : "";
    t.updated_at = col("updated_at") ? col("updated_at") : "";
    return t;
}

static std::string mail_template_array_literal(const std::vector<std::string> &values)
{
    std::string result = "{";
    for (size_t i = 0; i < values.size(); ++i)
    {
        if (i)
            result += ",";
        result += "\"";
        for (char c : values[i])
        {
            if (c == '\\' || c == '"')
                result += '\\';
            result += c;
        }
        result += "\"";
    }
    result += "}";
    return result;
}

static bool mail_template_command_ok(PGresult *res)
{
    const bool ok = PQresultStatus(res) == PGRES_COMMAND_OK;
    PQclear(res);
    return ok;
}

std::vector<MailTemplate> Database::list_mail_templates()
{
    ensure_connected();
    PGresult *res = PQexec(conn_,
                           "SELECT id, name, department, subject, body, recipients, cc, is_default, created_at, updated_at "
                           "FROM mail_templates ORDER BY department, is_default DESC, name");

    if (PQresultStatus(res) != PGRES_TUPLES_OK)
    {
        std::string err = PQresultErrorMessage(res);
        PQclear(res);
        throw std::runtime_error("list_mail_templates: " + err);
    }
    std::vector<MailTemplate> out;
    int n = PQntuples(res);
    out.reserve(n);
    for (int i = 0; i < n; ++i)
        out.push_back(row_to_mail_template(res, i));
    PQclear(res);
    return out;
}

std::vector<MailTemplate> Database::list_mail_templates(const std::string &department)
{
    ensure_connected();
    const char *params[1] = {department.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, name, department, subject, body, recipients, cc, is_default, created_at, updated_at "
                                 "FROM mail_templates WHERE department = $1 ORDER BY is_default DESC, name",
                                 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK)
    {
        std::string err = PQresultErrorMessage(res);
        PQclear(res);
        throw std::runtime_error("list_mail_templates: " + err);
    }
    std::vector<MailTemplate> out;
    const int n = PQntuples(res);
    out.reserve(n);
    for (int i = 0; i < n; ++i)
        out.push_back(row_to_mail_template(res, i));
    PQclear(res);
    return out;
}

std::optional<MailTemplate> Database::get_mail_template_by_department(const std::string &department)
{
    ensure_connected();
    const char *params[1] = {department.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, name, department, subject, body, recipients, cc, is_default, created_at, updated_at "
                                 "FROM mail_templates WHERE department = $1 ORDER BY is_default DESC, name LIMIT 1",
                                 1, nullptr, params, nullptr, nullptr, 0);

    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        return std::nullopt;
    }
    MailTemplate t = row_to_mail_template(res, 0);
    PQclear(res);
    return t;
}

std::optional<MailTemplate> Database::get_mail_template_by_id(const std::string &id)
{
    ensure_connected();
    const char *params[1] = {id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, name, department, subject, body, recipients, cc, is_default, created_at, updated_at "
                                 "FROM mail_templates WHERE id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        return std::nullopt;
    }
    MailTemplate t = row_to_mail_template(res, 0);
    PQclear(res);
    return t;
}

std::optional<MailTemplate> Database::create_mail_template(const std::string &name,
                                                           const std::string &department,
                                                           const std::string &subject,
                                                           const std::string &body,
                                                           const std::vector<std::string> &recipients,
                                                           const std::vector<std::string> &cc,
                                                           bool is_default)
{
    ensure_connected();
    if (!mail_template_command_ok(PQexec(conn_, "BEGIN")))
        return std::nullopt;
    if (is_default)
    {
        const char *params[1] = {department.c_str()};
        if (!mail_template_command_ok(PQexecParams(conn_,
                                                   "UPDATE mail_templates SET is_default = FALSE WHERE department = $1 AND is_default = TRUE",
                                                   1, nullptr, params, nullptr, nullptr, 0)))
        {
            mail_template_command_ok(PQexec(conn_, "ROLLBACK"));
            return std::nullopt;
        }
    }

    const std::string recipients_arr = mail_template_array_literal(recipients);
    const std::string cc_arr = mail_template_array_literal(cc);
    const char *is_default_str = is_default ? "true" : "false";
    const char *params[7] = {name.c_str(), department.c_str(), subject.c_str(), body.c_str(),
                             recipients_arr.c_str(), cc_arr.c_str(), is_default_str};
    PGresult *res = PQexecParams(conn_,
                                 "INSERT INTO mail_templates (name, department, subject, body, recipients, cc, is_default) "
                                 "VALUES ($1, $2, $3, $4, $5::text[], $6::text[], $7::boolean) "
                                 "RETURNING id, name, department, subject, body, recipients, cc, is_default, created_at, updated_at",
                                 7, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        mail_template_command_ok(PQexec(conn_, "ROLLBACK"));
        return std::nullopt;
    }
    MailTemplate t = row_to_mail_template(res, 0);
    PQclear(res);
    if (!mail_template_command_ok(PQexec(conn_, "COMMIT")))
    {
        mail_template_command_ok(PQexec(conn_, "ROLLBACK"));
        return std::nullopt;
    }
    return t;
}

std::optional<MailTemplate> Database::update_mail_template(const std::string &id,
                                                           const std::string &name,
                                                           const std::string &subject,
                                                           const std::string &body,
                                                           const std::vector<std::string> &recipients,
                                                           const std::vector<std::string> &cc,
                                                           bool is_default)
{
    ensure_connected();
    if (!mail_template_command_ok(PQexec(conn_, "BEGIN")))
        return std::nullopt;
    if (is_default)
    {
        const char *params[1] = {id.c_str()};
        if (!mail_template_command_ok(PQexecParams(conn_,
                                                   "UPDATE mail_templates SET is_default = FALSE "
                                                   "WHERE department = (SELECT department FROM mail_templates WHERE id = $1) "
                                                   "AND is_default = TRUE AND id != $1",
                                                   1, nullptr, params, nullptr, nullptr, 0)))
        {
            mail_template_command_ok(PQexec(conn_, "ROLLBACK"));
            return std::nullopt;
        }
    }

    const std::string recipients_arr = mail_template_array_literal(recipients);
    const std::string cc_arr = mail_template_array_literal(cc);
    const char *is_default_str = is_default ? "true" : "false";
    const char *params[7] = {id.c_str(), name.c_str(), subject.c_str(), body.c_str(),
                             recipients_arr.c_str(), cc_arr.c_str(), is_default_str};
    PGresult *res = PQexecParams(conn_,
                                 "UPDATE mail_templates SET name=$2, subject=$3, body=$4, recipients=$5::text[], "
                                 "cc=$6::text[], is_default=$7::boolean WHERE id=$1 "
                                 "RETURNING id, name, department, subject, body, recipients, cc, is_default, created_at, updated_at",
                                 7, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        mail_template_command_ok(PQexec(conn_, "ROLLBACK"));
        return std::nullopt;
    }
    MailTemplate t = row_to_mail_template(res, 0);
    PQclear(res);
    if (!mail_template_command_ok(PQexec(conn_, "COMMIT")))
    {
        mail_template_command_ok(PQexec(conn_, "ROLLBACK"));
        return std::nullopt;
    }
    return t;
}

bool Database::delete_mail_template(const std::string &id)
{
    ensure_connected();
    const char *params[1] = {id.c_str()};
    return mail_template_command_ok(PQexecParams(conn_,
                                                 "DELETE FROM mail_templates WHERE id = $1",
                                                 1, nullptr, params, nullptr, nullptr, 0));
}

std::optional<MailTemplate> Database::upsert_mail_template(const std::string &department,
                                                           const std::string &subject,
                                                           const std::string &body,
                                                           const std::vector<std::string> &recipients,
                                                           const std::vector<std::string> &cc)
{
    auto templates = list_mail_templates(department);
    const auto existing = std::find_if(templates.begin(), templates.end(),
                                       [](const MailTemplate &tpl) { return tpl.is_default; });
    if (existing != templates.end())
        return update_mail_template(existing->id, existing->name, subject, body, recipients, cc, true);
    if (!templates.empty())
    {
        const auto &tpl = templates.front();
        return update_mail_template(tpl.id, tpl.name, subject, body, recipients, cc, true);
    }
    return create_mail_template("Standard", department, subject, body, recipients, cc, true);
}

// ---- Event templates ---------------------------------------------------------

static auto event_template_query(PGconn *conn, const char *sql, int count = 0,
                                  const char *const *params = nullptr)
{
    std::unique_ptr<PGresult, decltype(&PQclear)> result(
        PQexecParams(conn, sql, count, nullptr, params, nullptr, nullptr, 0), PQclear);
    if (PQresultStatus(result.get()) != PGRES_TUPLES_OK &&
        PQresultStatus(result.get()) != PGRES_COMMAND_OK)
        throw std::runtime_error("event templates: " + std::string(PQresultErrorMessage(result.get())));
    return result;
}

static void lock_event_template_department(PGconn *conn, const std::string &department)
{
    const char *params[] = {department.c_str()};
    event_template_query(conn, "SELECT name FROM departments WHERE name = $1 FOR UPDATE", 1, params);
}

EventTemplate Database::row_to_event_template(PGresult *res, int row)
{
    auto col = [&](const char *name) -> const char *
    {
        int c = PQfnumber(res, name);
        if (c < 0 || PQgetisnull(res, row, c))
            return nullptr;
        return PQgetvalue(res, row, c);
    };
    EventTemplate t;
    t.id = col("id") ? col("id") : "";
    t.name = col("name") ? col("name") : "";
    t.department = col("department") ? col("department") : "";
    t.title = col("title") ? col("title") : "";
    t.body = col("body") ? col("body") : "";
    t.is_default = col("is_default") && std::string(col("is_default")) == "t";
    t.created_at = col("created_at") ? col("created_at") : "";
    t.updated_at = col("updated_at") ? col("updated_at") : "";
    return t;
}

std::vector<EventTemplate> Database::list_event_templates()
{
    ensure_connected();
    auto res = event_template_query(conn_,
        "SELECT * FROM event_templates ORDER BY department, lower(name), name, id");
    std::vector<EventTemplate> out;
    for (int i = 0; i < PQntuples(res.get()); ++i)
        out.push_back(row_to_event_template(res.get(), i));
    return out;
}

std::vector<EventTemplate> Database::list_event_templates(const std::string &department)
{
    ensure_connected();
    const char *params[] = {department.c_str()};
    auto res = event_template_query(conn_,
        "SELECT * FROM event_templates WHERE department = $1 ORDER BY lower(name), name, id", 1, params);
    std::vector<EventTemplate> out;
    for (int i = 0; i < PQntuples(res.get()); ++i)
        out.push_back(row_to_event_template(res.get(), i));
    return out;
}

std::optional<EventTemplate> Database::get_event_template_by_department(const std::string &department)
{
    ensure_connected();
    const char *params[] = {department.c_str()};
    auto res = event_template_query(conn_,
        "SELECT * FROM event_templates WHERE department = $1 "
        "ORDER BY is_default DESC, lower(name), name, id LIMIT 1", 1, params);
    if (PQntuples(res.get()) == 0) return std::nullopt;
    return row_to_event_template(res.get(), 0);
}

std::optional<EventTemplate> Database::get_event_template_by_id(const std::string &id)
{
    ensure_connected();
    const char *params[] = {id.c_str()};
    auto res = event_template_query(conn_, "SELECT * FROM event_templates WHERE id = $1", 1, params);
    if (PQntuples(res.get()) == 0) return std::nullopt;
    return row_to_event_template(res.get(), 0);
}

std::optional<EventTemplate> Database::create_event_template(const std::string &name,
                                                              const std::string &department,
                                                              const std::string &title,
                                                              const std::string &body,
                                                              bool is_default)
{
    ensure_connected();
    event_template_query(conn_, "BEGIN");
    try
    {
        lock_event_template_department(conn_, department);
        if (is_default)
        {
            const char *params[] = {department.c_str()};
            event_template_query(conn_,
                "UPDATE event_templates SET is_default = FALSE WHERE department = $1 AND is_default", 1, params);
        }
        const char *params[] = {name.c_str(), department.c_str(), title.c_str(), body.c_str(),
                                 is_default ? "true" : "false"};
        auto res = event_template_query(conn_,
            "INSERT INTO event_templates (name, department, title, body, is_default) "
            "VALUES ($1, $2, $3, $4, $5::boolean) RETURNING *", 5, params);
        auto tpl = row_to_event_template(res.get(), 0);
        event_template_query(conn_, "COMMIT");
        return tpl;
    }
    catch (...)
    {
        event_template_query(conn_, "ROLLBACK");
        throw;
    }
}

std::optional<EventTemplate> Database::update_event_template(const std::string &id,
                                                              const std::optional<std::string> &name,
                                                              const std::optional<std::string> &title,
                                                              const std::optional<std::string> &body,
                                                              const std::optional<bool> &is_default)
{
    ensure_connected();
    event_template_query(conn_, "BEGIN");
    try
    {
        const auto existing = get_event_template_by_id(id);
        if (!existing)
        {
            event_template_query(conn_, "ROLLBACK");
            return std::nullopt;
        }
        lock_event_template_department(conn_, existing->department);
        if (is_default.value_or(false))
        {
            const char *params[] = {existing->department.c_str(), id.c_str()};
            event_template_query(conn_,
                "UPDATE event_templates SET is_default = FALSE WHERE department = $1 AND id != $2 AND is_default",
                2, params);
        }
        const char *params[] = {id.c_str(), name ? name->c_str() : nullptr,
                                 title ? title->c_str() : nullptr, body ? body->c_str() : nullptr,
                                 is_default ? (*is_default ? "true" : "false") : nullptr};
        auto res = event_template_query(conn_,
            "UPDATE event_templates SET name = COALESCE($2, name), title = COALESCE($3, title), "
            "body = COALESCE($4, body), is_default = COALESCE($5::boolean, is_default) WHERE id = $1 RETURNING *",
            5, params);
        if (PQntuples(res.get()) == 0)
        {
            event_template_query(conn_, "ROLLBACK");
            return std::nullopt;
        }
        auto tpl = row_to_event_template(res.get(), 0);
        event_template_query(conn_, "COMMIT");
        return tpl;
    }
    catch (...)
    {
        event_template_query(conn_, "ROLLBACK");
        throw;
    }
}

bool Database::delete_event_template(const std::string &id)
{
    ensure_connected();
    const char *params[] = {id.c_str()};
    auto res = event_template_query(conn_, "DELETE FROM event_templates WHERE id = $1 RETURNING id", 1, params);
    return PQntuples(res.get()) != 0;
}

std::optional<EventTemplate> Database::upsert_event_template(const std::string &department,
                                                             const std::string &title,
                                                             const std::string &body)
{
    ensure_connected();
    event_template_query(conn_, "BEGIN");
    try
    {
        lock_event_template_department(conn_, department);
        const auto existing = get_event_template_by_department(department);
        const char *params[] = {existing ? existing->id.c_str() : department.c_str(), title.c_str(), body.c_str()};
        auto res = event_template_query(conn_, existing
            ? "UPDATE event_templates SET title = $2, body = $3, is_default = TRUE WHERE id = $1::uuid RETURNING *"
            : "INSERT INTO event_templates (name, department, title, body, is_default) "
              "VALUES ('Standard', $1, $2, $3, TRUE) RETURNING *", 3, params);
        if (PQntuples(res.get()) == 0)
        {
            event_template_query(conn_, "ROLLBACK");
            return std::nullopt;
        }
        auto tpl = row_to_event_template(res.get(), 0);
        event_template_query(conn_, "COMMIT");
        return tpl;
    }
    catch (...)
    {
        event_template_query(conn_, "ROLLBACK");
        throw;
    }
}

// ---- Event publications -----------------------------------------------------

EventPublication Database::row_to_event_publication(PGresult *res, int row)
{
    auto col = [&](const char *name) -> const char *
    {
        int c = PQfnumber(res, name);
        if (c < 0 || PQgetisnull(res, row, c))
            return nullptr;
        return PQgetvalue(res, row, c);
    };
    EventPublication p;
    p.id = col("id") ? col("id") : "";
    p.activity_id = col("activity_id") ? col("activity_id") : "";
    p.published_by = col("published_by") ? col("published_by") : "";
    p.title = col("title") ? col("title") : "";
    p.body_html = col("body_html") ? col("body_html") : "";
    p.wp_event_id = col("wp_event_id") ? col("wp_event_id") : "";
    p.published_at = col("published_at") ? col("published_at") : "";
    return p;
}

std::optional<EventPublication> Database::get_event_publication(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, activity_id, published_by, title, body_html, wp_event_id, published_at "
                                 "FROM event_publications WHERE activity_id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        return std::nullopt;
    }
    EventPublication p = row_to_event_publication(res, 0);
    PQclear(res);
    return p;
}

std::optional<EventPublication> Database::upsert_event_publication(const std::string &activity_id,
                                                                   const std::string &published_by,
                                                                   const std::string &title,
                                                                   const std::string &body_html)
{
    ensure_connected();
    const char *params[4] = {activity_id.c_str(), published_by.c_str(), title.c_str(), body_html.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "INSERT INTO event_publications (activity_id, published_by, title, body_html) "
                                 "VALUES ($1, $2, $3, $4) "
                                 "ON CONFLICT (activity_id) DO UPDATE SET "
                                 "published_by = EXCLUDED.published_by, title = EXCLUDED.title, "
                                 "body_html = EXCLUDED.body_html, published_at = NOW() "
                                 "RETURNING id, activity_id, published_by, title, body_html, wp_event_id, published_at",
                                 4, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        return std::nullopt;
    }
    EventPublication p = row_to_event_publication(res, 0);
    PQclear(res);
    return p;
}

bool Database::update_event_publication_wp_id(const std::string &activity_id, const std::string &wp_event_id)
{
    ensure_connected();
    const char *params[2] = {wp_event_id.c_str(), activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "UPDATE event_publications SET wp_event_id = $1 WHERE activity_id = $2",
                                 2, nullptr, params, nullptr, nullptr, 0);
    // False also when the publication is gone (e.g. its activity was deleted meanwhile).
    bool ok = PQresultStatus(res) == PGRES_COMMAND_OK && std::string(PQcmdTuples(res)) != "0";
    PQclear(res);
    return ok;
}

bool Database::delete_event_publication(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "DELETE FROM event_publications WHERE activity_id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    bool ok = PQresultStatus(res) == PGRES_COMMAND_OK;
    PQclear(res);
    return ok;
}

// ---- Sent mails log ---------------------------------------------------------

SentMail Database::row_to_sent_mail(PGresult *res, int row)
{
    auto col = [&](const char *name) -> const char *
    {
        int c = PQfnumber(res, name);
        if (c < 0 || PQgetisnull(res, row, c))
            return nullptr;
        return PQgetvalue(res, row, c);
    };
    SentMail m;
    m.id = col("id") ? col("id") : "";
    m.activity_id = col("activity_id") ? col("activity_id") : "";
    m.sender_id = col("sender_id") ? col("sender_id") : "";
    m.sender_email = col("sender_email") ? col("sender_email") : "";
    if (col("to_emails"))
        m.to_emails = parse_pg_array(col("to_emails"));
    if (col("cc_emails"))
        m.cc_emails = parse_pg_array(col("cc_emails"));
    m.subject = col("subject") ? col("subject") : "";
    m.body_html = col("body_html") ? col("body_html") : "";
    m.sent_at = col("sent_at") ? col("sent_at") : "";
    return m;
}

std::optional<SentMail> Database::log_sent_mail(const std::string &activity_id,
                                                const std::string &sender_id,
                                                const std::string &sender_email,
                                                const std::vector<std::string> &to_emails,
                                                const std::vector<std::string> &cc_emails,
                                                const std::string &subject,
                                                const std::string &body_html)
{
    ensure_connected();
    auto build_arr = [](const std::vector<std::string> &v)
    {
        std::string s = "{";
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (i > 0)
                s += ",";
            s += "\"" + v[i] + "\"";
        }
        s += "}";
        return s;
    };
    std::string to_arr = build_arr(to_emails);
    std::string cc_arr = build_arr(cc_emails);
    const char *params[7] = {activity_id.c_str(), sender_id.c_str(), sender_email.c_str(),
                             to_arr.c_str(), cc_arr.c_str(), subject.c_str(), body_html.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "INSERT INTO sent_mails (activity_id, sender_id, sender_email, to_emails, cc_emails, subject, body_html) "
                                 "VALUES ($1, $2, $3, $4::text[], $5::text[], $6, $7) "
                                 "RETURNING id, activity_id, sender_id, sender_email, to_emails, cc_emails, subject, body_html, sent_at",
                                 7, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        std::string err = PQresultErrorMessage(res);
        PQclear(res);
        fprintf(stderr, "[log_sent_mail] %s\n", err.c_str());
        return std::nullopt;
    }
    SentMail m = row_to_sent_mail(res, 0);
    PQclear(res);
    return m;
}

std::vector<SentMail> Database::list_sent_mails(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, activity_id, sender_id, sender_email, to_emails, cc_emails, subject, body_html, sent_at "
                                 "FROM sent_mails WHERE activity_id = $1 ORDER BY sent_at DESC",
                                 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK)
    {
        PQclear(res);
        return {};
    }
    std::vector<SentMail> out;
    int n = PQntuples(res);
    out.reserve(n);
    for (int i = 0; i < n; ++i)
        out.push_back(row_to_sent_mail(res, i));
    PQclear(res);
    return out;
}

// ---- send_mail via Microsoft Graph ------------------------------------------

static size_t graph_write_cb(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto *resp = static_cast<std::string *>(userdata);
    resp->append(ptr, size * nmemb);
    return size * nmemb;
}

bool Database::send_mail(const std::string &access_token,
                         const std::string &from_email,
                         const std::vector<std::string> &to_emails,
                         const std::vector<std::string> &cc_emails,
                         const std::string &subject,
                         const std::string &body_html)
{
    (void)from_email; // Graph /me/sendMail sends as the authenticated user

    // Build Graph API JSON payload
    nlohmann::json to_arr = nlohmann::json::array();
    for (auto &email : to_emails)
    {
        to_arr.push_back({{"emailAddress", {{"address", email}}}});
    }
    nlohmann::json cc_arr = nlohmann::json::array();
    for (auto &email : cc_emails)
    {
        cc_arr.push_back({{"emailAddress", {{"address", email}}}});
    }

    nlohmann::json message = {
        {"subject", subject},
        {"body", {{"contentType", "HTML"}, {"content", body_html}}},
        {"toRecipients", to_arr}};
    if (!cc_arr.empty())
        message["ccRecipients"] = cc_arr;
    nlohmann::json payload = {
        {"message", message},
        {"saveToSentItems", true}};

    std::string url = "https://graph.microsoft.com/v1.0/me/sendMail";
    std::string json_body = payload.dump();
    std::string response_body;

    CURL *curl = curl_easy_init();
    if (!curl)
        return false;

    struct curl_slist *headers = nullptr;
    std::string auth_hdr = "Authorization: Bearer " + access_token;
    headers = curl_slist_append(headers, auth_hdr.c_str());
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_body.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, graph_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK || (http_code != 202 && http_code != 200))
    {
        fprintf(stderr, "[send_mail] HTTP %ld: %s\n", http_code, response_body.c_str());
        return false;
    }
    return true;
}

// ---- Mail drafts ------------------------------------------------------------

MailDraft Database::row_to_mail_draft(PGresult *res, int row)
{
    auto col = [&](const char *name) -> const char *
    {
        int c = PQfnumber(res, name);
        if (c < 0 || PQgetisnull(res, row, c))
            return nullptr;
        return PQgetvalue(res, row, c);
    };
    MailDraft d;
    d.id = col("id") ? col("id") : "";
    d.activity_id = col("activity_id") ? col("activity_id") : "";
    if (col("recipients"))
        d.recipients = parse_pg_array(col("recipients"));
    if (col("cc"))
        d.cc = parse_pg_array(col("cc"));
    d.subject = col("subject") ? col("subject") : "";
    d.body_html = col("body_html") ? col("body_html") : "";
    d.updated_by = col("updated_by") ? col("updated_by") : "";
    d.updated_at = col("updated_at") ? col("updated_at") : "";
    return d;
}

std::optional<MailDraft> Database::get_mail_draft(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, activity_id, recipients, cc, subject, body_html, updated_by, updated_at "
                                 "FROM mail_drafts WHERE activity_id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        return std::nullopt;
    }
    MailDraft d = row_to_mail_draft(res, 0);
    PQclear(res);
    return d;
}

std::optional<MailDraft> Database::upsert_mail_draft(const std::string &activity_id,
                                                     const std::vector<std::string> &recipients,
                                                     const std::vector<std::string> &cc,
                                                     const std::string &subject,
                                                     const std::string &body_html,
                                                     const std::string &updated_by)
{
    ensure_connected();
    auto build_arr = [](const std::vector<std::string> &v)
    {
        std::string s = "{";
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (i > 0)
                s += ",";
            s += "\"" + v[i] + "\"";
        }
        s += "}";
        return s;
    };
    std::string recip_arr = build_arr(recipients);
    std::string cc_arr = build_arr(cc);
    const char *params[6] = {activity_id.c_str(), recip_arr.c_str(), cc_arr.c_str(), subject.c_str(),
                             body_html.c_str(), updated_by.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "INSERT INTO mail_drafts (activity_id, recipients, cc, subject, body_html, updated_by) "
                                 "VALUES ($1, $2::text[], $3::text[], $4, $5, $6) "
                                 "ON CONFLICT (activity_id) DO UPDATE SET recipients = EXCLUDED.recipients, cc = EXCLUDED.cc, "
                                 "subject = EXCLUDED.subject, body_html = EXCLUDED.body_html, updated_by = EXCLUDED.updated_by "
                                 "RETURNING id, activity_id, recipients, cc, subject, body_html, updated_by, updated_at",
                                 6, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        std::string err = PQresultErrorMessage(res);
        PQclear(res);
        fprintf(stderr, "[upsert_mail_draft] %s\n", err.c_str());
        return std::nullopt;
    }
    MailDraft d = row_to_mail_draft(res, 0);
    PQclear(res);
    return d;
}

bool Database::delete_mail_draft(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "DELETE FROM mail_drafts WHERE activity_id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    bool ok = PQresultStatus(res) == PGRES_COMMAND_OK;
    PQclear(res);
    return ok;
}

FormDraft Database::row_to_form_draft(PGresult *res, int row)
{
    auto col = [&](const char *name) -> const char *
    {
        int c = PQfnumber(res, name);
        if (c < 0 || PQgetisnull(res, row, c))
            return nullptr;
        return PQgetvalue(res, row, c);
    };
    FormDraft d;
    d.id = col("id") ? col("id") : "";
    d.activity_id = col("activity_id") ? col("activity_id") : "";
    d.form_type = col("form_type") ? col("form_type") : "";
    d.title = col("title") ? col("title") : "";
    d.questions_json = col("questions_json") ? col("questions_json") : "[]";
    d.updated_by = col("updated_by") ? col("updated_by") : "";
    d.updated_at = col("updated_at") ? col("updated_at") : "";
    return d;
}

std::optional<FormDraft> Database::get_form_draft(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "SELECT id, activity_id, form_type, title, questions_json, updated_by, updated_at "
                                 "FROM form_drafts WHERE activity_id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        PQclear(res);
        return std::nullopt;
    }
    FormDraft d = row_to_form_draft(res, 0);
    PQclear(res);
    return d;
}

std::optional<FormDraft> Database::upsert_form_draft(const std::string &activity_id,
                                                     const std::string &form_type,
                                                     const std::string &title,
                                                     const std::string &questions_json,
                                                     const std::string &updated_by)
{
    ensure_connected();
    const char *params[5] = {activity_id.c_str(), form_type.c_str(), title.c_str(),
                             questions_json.c_str(), updated_by.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "INSERT INTO form_drafts (activity_id, form_type, title, questions_json, updated_by) "
                                 "VALUES ($1, $2, $3, $4::jsonb, $5) "
                                 "ON CONFLICT (activity_id) DO UPDATE SET form_type = EXCLUDED.form_type, "
                                 "title = EXCLUDED.title, questions_json = EXCLUDED.questions_json, updated_by = EXCLUDED.updated_by "
                                 "RETURNING id, activity_id, form_type, title, questions_json, updated_by, updated_at",
                                 5, nullptr, params, nullptr, nullptr, 0);
    if (PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        std::string err = PQresultErrorMessage(res);
        PQclear(res);
        fprintf(stderr, "[upsert_form_draft] %s\n", err.c_str());
        return std::nullopt;
    }
    FormDraft d = row_to_form_draft(res, 0);
    PQclear(res);
    return d;
}

bool Database::delete_form_draft(const std::string &activity_id)
{
    ensure_connected();
    const char *params[1] = {activity_id.c_str()};
    PGresult *res = PQexecParams(conn_,
                                 "DELETE FROM form_drafts WHERE activity_id = $1",
                                 1, nullptr, params, nullptr, nullptr, 0);
    bool ok = PQresultStatus(res) == PGRES_COMMAND_OK;
    PQclear(res);
    return ok;
}
