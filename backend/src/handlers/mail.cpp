#include "handlers/handler_deps.hpp"
#include "infra/notification_delivery.hpp"
#include "infra/audit.hpp"

#include <algorithm>
#include <curl/curl.h>

static nlohmann::json template_to_json(const MailTemplate &t)
{
    return {
        {"id", t.id},
        {"name", t.name},
        {"department", t.department},
        {"subject", t.subject},
        {"body", t.body},
        {"recipients", t.recipients},
        {"cc", t.cc},
        {"is_default", t.is_default},
        {"created_at", t.created_at},
        {"updated_at", t.updated_at}};
}

static std::vector<std::string> template_recipients(const nlohmann::json &j, const char *key)
{
    std::vector<std::string> values;
    if (j.contains(key) && j[key].is_array())
    {
        for (const auto &value : j[key])
        {
            if (value.is_string() && !value.get<std::string>().empty())
                values.push_back(value.get<std::string>());
        }
    }
    return values;
}

static bool is_uuid_path_segment(const std::string &value)
{
    return value.size() == 36 && value[8] == '-' && value[13] == '-' &&
           value[18] == '-' && value[23] == '-';
}

static bool can_send_mail_for_activity(const RolePermission &perm, const UserRecord &user,
                                       const Activity &activity, const std::string &email)
{
    if (is_admin(user))
        return true;
    if (perm.mail_send_scope == "all")
        return true;
    if (perm.mail_send_scope == "same_dept")
    {
        return (user.department &&
                std::find(activity.departments.begin(), activity.departments.end(), *user.department) != activity.departments.end()) ||
               is_activity_responsible(activity, user, email);
    }
    if (perm.mail_send_scope == "own")
        return is_activity_responsible(activity, user, email);
    return false;
}

static bool can_use_activity_department(const RolePermission &perm, const UserRecord &user,
                                       const Activity &activity, const std::string &scope,
                                       const std::string &email, const std::string &department)
{
    if (std::find(activity.departments.begin(), activity.departments.end(), department) == activity.departments.end())
        return false;
    if (is_admin(user) || scope == "all")
        return true;
    if (scope == "own")
        return is_activity_responsible(activity, user, email);
    if (scope == "same_dept" || scope == "own_dept")
        return (user.department && *user.department == department) ||
               is_activity_responsible(activity, user, email);
    return false;
}

// Mail drafts and sent mails belong to one activity: require mail rights for that activity.
static bool can_send_mail_for_activity_id(Database &db, const UserRecord &user,
                                          const std::string &activity_id, const std::string &email)
{
    if (is_admin(user))
        return true;
    auto perm = db.get_role_permission(user.role);
    if (!perm || perm->mail_send_scope == "none")
        return false;
    auto activity = db.get_activity_by_id(activity_id);
    return activity && can_send_mail_for_activity(*perm, user, *activity, email);
}

// Form drafts follow the same form_scope rules as the activity's signup form.
static bool can_manage_form_for_activity_id(Database &db, const UserRecord &user,
                                            const std::string &activity_id, const std::string &email)
{
    if (is_admin(user))
        return true;
    auto perm = db.get_role_permission(user.role);
    auto activity = db.get_activity_by_id(activity_id);
    return perm && activity && can_manage_activity_form(*perm, user, *activity, email);
}

// ---- GET /mail-templates ----------------------------------------------------

void handle_get_mail_templates(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;
    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        const std::string ckey = cache_key(db, "mail_templates", cache_user_scope(claims, current_user));
        if (auto cached = redis_cache().get(ckey))
        {
            send_json(res, 200, *cached);
            return;
        }
        auto perm = db.get_role_permission(current_user->role);
        if (!is_admin(*current_user) && (!perm || perm->mail_templates_scope == "none"))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }

        auto templates = db.list_mail_templates();
        nlohmann::json arr = nlohmann::json::array();
        for (auto &t : templates)
        {
            // own_dept: only templates for user's own department
            if (!is_admin(*current_user) && perm->mail_templates_scope == "own_dept")
            {
                if (!current_user->department || t.department != *current_user->department)
                    continue;
            }
            arr.push_back(template_to_json(t));
        }
        std::string body = arr.dump();
        redis_cache().setex(ckey, response_cache_ttl_seconds(), body);
        send_json(res, 200, body);
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- GET /mail-templates/:department ----------------------------------------

void handle_get_mail_template(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;
    std::string department = url_decode(std::string{req->getParameter(0)});
    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        auto perm = db.get_role_permission(current_user->role);
        if (!is_admin(*current_user) && (!perm || perm->mail_templates_scope == "none"))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        if (!is_admin(*current_user) && perm->mail_templates_scope == "own_dept")
        {
            if (!current_user->department || *current_user->department != department)
            {
                send_json(res, 403, R"({"error":"Keine Berechtigung"})");
                return;
            }
        }

        auto tpl = db.get_mail_template_by_department(department);
        if (!tpl)
        {
            send_json(res, 404, R"({"error":"template not found"})");
            return;
        }
        send_json(res, 200, template_to_json(*tpl).dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- GET /activities/:id/mail-context --------------------------------------

void handle_get_mail_composer_context(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter(0)};

    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }

        auto activity = db.get_activity_by_id(activity_id);
        if (!activity)
        {
            send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
            return;
        }

        auto perm = db.get_role_permission(current_user->role);
        if (!perm || !can_send_mail_for_activity(*perm, *current_user, *activity, claims.email))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }

        nlohmann::json out = {
            {"template", nullptr},
            {"form", {{"exists", false}, {"public_slug", nullptr}}},
        };

        if (auto form = db.get_form_for_activity(activity_id))
        {
            out["form"] = {
                {"exists", true},
                {"public_slug", form->public_slug},
            };
        }

        std::optional<std::string> department_context;
        const std::string requested_department = url_decode(std::string{req->getQuery("department")});
        if (!requested_department.empty())
        {
            if (!is_admin(*current_user) &&
                (!perm || !can_use_activity_department(*perm, *current_user, *activity,
                                                       perm->mail_send_scope, claims.email, requested_department)))
            {
                send_json(res, 403, R"({"error":"Keine Berechtigung für diese Stufe"})");
                return;
            }
            department_context = requested_department;
        }
        else
            department_context = current_user->department
            ? current_user->department
            : (activity->departments.size() == 1
                ? std::optional<std::string>(activity->departments.front())
                : std::nullopt);
        if (department_context)
        {
            auto templates = db.list_mail_templates(*department_context);
            nlohmann::json template_list = nlohmann::json::array();
            for (const auto &tpl : templates)
                template_list.push_back(template_to_json(tpl));
            out["templates"] = template_list;
            auto default_template = std::find_if(templates.begin(), templates.end(),
                                                 [](const MailTemplate &tpl) { return tpl.is_default; });
            if (default_template != templates.end())
            {
                out["template"] = template_to_json(*default_template);
            }
        }

        send_json(res, 200, out.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- POST /mail-templates ---------------------------------------------------

void handle_post_mail_template(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;
    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto permission = db.get_role_permission(current_user->role);

    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, current_user, permission, &db, &wm](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;
        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }
        const std::string name = j.value("name", "");
        const std::string department = j.value("department", "");
        const std::string subject = j.value("subject", "");
        const std::string body = j.value("body", "");
        const bool is_default = j.value("is_default", false);
        if (name.empty() || department.empty()) {
            send_json(res, 400, R"({"error":"name und department erforderlich"})");
            return;
        }
        if (!can_manage_department_scope(*current_user,
                                         permission ? permission->mail_templates_scope : "none",
                                         department)) {
            send_json(res, 403, R"({"error":"Keine Berechtigung für dieses Department"})");
            return;
        }
        try {
            auto tpl = db.create_mail_template(name, department, subject, body,
                                               template_recipients(j, "recipients"),
                                               template_recipients(j, "cc"), is_default);
            if (!tpl) {
                send_json(res, 500, R"({"error":"Datenbankfehler"})");
                return;
            }
            nlohmann::json msg = {{"event", "template_updated"}, {"template", template_to_json(*tpl)}};
            wm.broadcast_template_update(TemplateKind::Mail, department, msg.dump());
            cache_bump_version(db, "mail_templates");
            send_json(res, 201, template_to_json(*tpl).dump());
        } catch (const std::exception &e) {
            send_internal_error(res, "handler", e);
        } });
}

// ---- PUT /mail-templates/:id (also supports the legacy department route) ----

void handle_put_mail_template(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    const std::string target = url_decode(std::string{req->getParameter(0)});
    std::optional<MailTemplate> existing;

    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        auto perm = db.get_role_permission(current_user->role);
        if (is_uuid_path_segment(target))
        {
            existing = db.get_mail_template_by_id(target);
            if (!existing)
            {
                send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
                return;
            }
        }
        const std::string department = existing ? existing->department : target;
        if (!can_manage_department_scope(*current_user, perm ? perm->mail_templates_scope : "none", department))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "mail template access", e);
        return;
    }
    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, target, existing, &db, &wm](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        const std::string name = j.value("name", existing ? existing->name : "Standard");
        const std::string subject = j.value("subject", "");
        const std::string body = j.value("body", "");
        const bool is_default = j.value("is_default", existing ? existing->is_default : true);
        const auto recipients = template_recipients(j, "recipients");
        const auto cc = template_recipients(j, "cc");
        const std::string department = existing ? existing->department : target;
        if (name.empty()) {
            send_json(res, 400, R"({"error":"name erforderlich"})");
            return;
        }

        try {
            auto tpl = existing
                ? db.update_mail_template(existing->id, name, subject, body, recipients, cc, is_default)
                : db.upsert_mail_template(department, subject, body, recipients, cc);
            if (!tpl) {
                send_json(res, 500, R"({"error":"Datenbankfehler"})");
                return;
            }
            nlohmann::json msg = {{"event", "template_updated"}, {"template", template_to_json(*tpl)}};
            wm.broadcast_template_update(TemplateKind::Mail, department, msg.dump());
            cache_bump_version(db, "mail_templates");
            send_json(res, 200, template_to_json(*tpl).dump());
        } catch (std::exception& e) {
            send_internal_error(res, "handler", e);
        } });
}

// ---- DELETE /mail-templates/:id --------------------------------------------

void handle_delete_mail_template(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;
    const std::string id{req->getParameter(0)};
    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        const auto mail_template = db.get_mail_template_by_id(id);
        if (!mail_template)
        {
            send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
            return;
        }
        const auto permission = db.get_role_permission(current_user->role);
        if (!can_manage_department_scope(*current_user,
                                         permission ? permission->mail_templates_scope : "none",
                                         mail_template->department))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        if (!db.delete_mail_template(id))
        {
            send_json(res, 500, R"({"error":"Datenbankfehler"})");
            return;
        }
        cache_bump_version(db, "mail_templates");
        send_json(res, 200, R"({"ok":true})");
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- Event templates --------------------------------------------------------

static nlohmann::json event_template_to_json(const EventTemplate &t)
{
    return {
        {"id", t.id},
        {"name", t.name},
        {"department", t.department},
        {"title", t.title},
        {"body", t.body},
        {"is_default", t.is_default},
        {"created_at", t.created_at},
        {"updated_at", t.updated_at}};
}

static nlohmann::json event_publication_to_json(const EventPublication &p)
{
    return {
        {"id", p.id},
        {"activity_id", p.activity_id},
        {"published_by", p.published_by},
        {"title", p.title},
        {"body_html", p.body_html},
        {"wp_event_id", p.wp_event_id.empty() ? nlohmann::json(nullptr) : nlohmann::json(p.wp_event_id)},
        {"published_at", p.published_at}};
}

// ---- GET /event-templates ---------------------------------------------------

void handle_get_event_templates(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 401, R"({"error":"Benutzer nicht gefunden"})");
            return;
        }

        auto perm = db.get_role_permission(current_user->role);
        if (!is_admin(*current_user) && (!perm || perm->event_templates_scope == "none"))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }

        nlohmann::json arr = nlohmann::json::array();
        for (const auto &tpl : db.list_event_templates())
        {
            if (can_manage_department_scope(*current_user, perm ? perm->event_templates_scope : "none", tpl.department))
                arr.push_back(event_template_to_json(tpl));
        }
        send_json(res, 200, arr.dump());
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "event templates", e);
    }
}

void handle_get_event_template_context(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims)) return;
    try
    {
        const auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        const auto activity = db.get_activity_by_id(std::string{req->getParameter(0)});
        if (!activity)
        {
            send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
            return;
        }
        const auto permission = db.get_role_permission(current_user->role);
        if (!is_admin(*current_user) &&
            (!permission || !can_publish_event(*permission, *current_user, *activity, claims.email)))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung für diese Aktivität"})");
            return;
        }
        nlohmann::json templates = nlohmann::json::array();
        std::optional<std::string> department_context;
        const std::string requested_department = url_decode(std::string{req->getQuery("department")});
        if (!requested_department.empty())
        {
            if (!is_admin(*current_user) && (!permission || !can_use_activity_department(
                    *permission, *current_user, *activity, permission->event_publish_scope,
                    claims.email, requested_department)))
            {
                send_json(res, 403, R"({"error":"Keine Berechtigung für diese Stufe"})");
                return;
            }
            department_context = requested_department;
        }
        else
            department_context = current_user->department
                ? current_user->department
                : (activity->departments.size() == 1
                    ? std::optional<std::string>(activity->departments.front())
                    : std::nullopt);
        if (department_context)
            for (const auto &tpl : db.list_event_templates(*department_context))
                templates.push_back(event_template_to_json(tpl));
        send_json(res, 200, nlohmann::json{{"templates", templates}}.dump());
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "event template context", e);
    }
}

// ---- GET /event-templates/:department ---------------------------------------

void handle_get_event_template(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 401, R"({"error":"Benutzer nicht gefunden"})");
            return;
        }

        std::string department = url_decode(std::string{req->getParameter(0)});

        auto perm = db.get_role_permission(current_user->role);
        bool can_templates = perm && perm->event_templates_scope != "none";
        bool can_publish = perm && perm->event_publish_scope != "none";
        if (!is_admin(*current_user) && !can_templates && !can_publish)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        if (!is_admin(*current_user) && !can_publish &&
            !can_manage_department_scope(*current_user, perm->event_templates_scope, department))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }

        auto tpl = db.get_event_template_by_department(department);
        if (!tpl)
        {
            send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
            return;
        }
        send_json(res, 200, event_template_to_json(*tpl).dump());
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "event template", e);
    }
}

static bool valid_event_template_input(const nlohmann::json &j, bool creating = false)
{
    if (!j.is_object()) return false;
    for (const auto *key : {"name", "department", "title", "body"})
        if (j.contains(key) && !j[key].is_string()) return false;
    if (j.contains("is_default") && !j["is_default"].is_boolean()) return false;
    if (j.contains("name") && trim_ascii(j["name"].get<std::string>()).empty()) return false;
    return !creating || (j.contains("name") && j.contains("department") &&
                         !trim_ascii(j["department"].get<std::string>()).empty());
}

void handle_post_event_template(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims)) return;
    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, claims, &db, &wm](std::string_view chunk, bool last)
    {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;
        const auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (!valid_event_template_input(j, true))
        {
            send_json(res, 400, R"({"error":"Name, Stufe oder Vorlagenfelder ungültig"})");
            return;
        }
        try
        {
            const auto current_user = resolve_user(db, claims);
            const auto permission = current_user ? db.get_role_permission(current_user->role) : std::nullopt;
            const std::string department = j["department"].get<std::string>();
            if (!current_user || !can_manage_department_scope(*current_user,
                    permission ? permission->event_templates_scope : "none", department))
            {
                send_json(res, 403, R"({"error":"Keine Berechtigung"})");
                return;
            }
            const auto departments = db.list_departments();
            if (std::none_of(departments.begin(), departments.end(),
                             [&](const auto &dept) { return dept.name == department; }))
            {
                send_json(res, 400, R"({"error":"Stufe nicht gefunden"})");
                return;
            }
            const auto tpl = db.create_event_template(trim_ascii(j["name"].get<std::string>()),
                department, j.value("title", ""), j.value("body", ""), j.value("is_default", false));
            if (!tpl)
            {
                send_json(res, 500, R"({"error":"Datenbankfehler"})");
                return;
            }
            wm.broadcast_template_update(TemplateKind::Event, department,
                nlohmann::json{{"event", "event_template_updated"}, {"template", event_template_to_json(*tpl)}}.dump());
            send_json(res, 201, event_template_to_json(*tpl).dump());
        }
        catch (const std::exception &e)
        {
            send_internal_error(res, "create event template", e);
        }
    });
}

// UUID updates patch only supplied fields; department PUT remains compatible.

void handle_put_event_template(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    const std::string target = url_decode(std::string{req->getParameter(0)});
    std::optional<EventTemplate> existing;
    std::string department = target;

    try
    {
        auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        auto perm = db.get_role_permission(current_user->role);
        if (is_uuid_path_segment(target))
        {
            existing = db.get_event_template_by_id(target);
            if (!existing)
            {
                send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
                return;
            }
            department = existing->department;
        }
        if (!can_manage_department_scope(*current_user, perm ? perm->event_templates_scope : "none", department))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "event template access", e);
        return;
    }
    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, target, existing, department, &db, &wm](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (!valid_event_template_input(j)) {
            send_json(res, 400, R"({"error":"Ungültige Vorlagenfelder"})");
            return;
        }
        if (existing && j.contains("department") && j["department"] != department) {
            send_json(res, 400, R"({"error":"Die Stufe einer Vorlage kann nicht geändert werden"})");
            return;
        }

        try {
            auto tpl = existing
                ? db.update_event_template(target,
                    j.contains("name") ? std::make_optional(trim_ascii(j["name"].get<std::string>())) : std::nullopt,
                    j.contains("title") ? std::make_optional(j["title"].get<std::string>()) : std::nullopt,
                    j.contains("body") ? std::make_optional(j["body"].get<std::string>()) : std::nullopt,
                    j.contains("is_default") ? std::make_optional(j["is_default"].get<bool>()) : std::nullopt)
                : db.upsert_event_template(department, j.value("title", ""), j.value("body", ""));
            if (!tpl) {
                send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
                return;
            }
            nlohmann::json msg = {{"event", "event_template_updated"}, {"template", event_template_to_json(*tpl)}};
            wm.broadcast_template_update(TemplateKind::Event, department, msg.dump());
            send_json(res, 200, event_template_to_json(*tpl).dump());
        } catch (std::exception& e) {
            send_internal_error(res, "handler", e);
        } });
}

void handle_delete_event_template(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims)) return;
    const std::string id{req->getParameter(0)};
    if (!is_uuid_path_segment(id))
    {
        send_json(res, 400, R"({"error":"Ungültige Vorlagen-ID"})");
        return;
    }
    try
    {
        const auto current_user = resolve_user(db, claims);
        if (!current_user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        const auto tpl = db.get_event_template_by_id(id);
        if (!tpl)
        {
            send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
            return;
        }
        const auto permission = db.get_role_permission(current_user->role);
        if (!can_manage_department_scope(*current_user,
                permission ? permission->event_templates_scope : "none", tpl->department))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
        if (!db.delete_event_template(id))
        {
            send_json(res, 404, R"({"error":"Vorlage nicht gefunden"})");
            return;
        }
        wm.broadcast_template_update(TemplateKind::Event, tpl->department,
            nlohmann::json{{"event", "event_template_deleted"}, {"id", id}, {"department", tpl->department}}.dump());
        send_json(res, 204, "");
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "delete event template", e);
    }
}

// ---- GET /activities/:id/event-publication -----------------------------------

void handle_get_event_publication(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 401, R"({"error":"Benutzer nicht gefunden"})");
        return;
    }

    std::string activity_id{req->getParameter(0)};
    auto pub = db.get_event_publication(activity_id);
    if (!pub)
    {
        send_json(res, 404, R"({"error":"Nicht veröffentlicht"})");
        return;
    }
    send_json(res, 200, event_publication_to_json(*pub).dump());
}

// ---- PUT /activities/:id/event-publication -----------------------------------

void handle_put_event_publication(HttpRes *res, HttpReq *req, Database &db)
{
    std::string auth_header{req->getHeader("authorization")};
    std::string token = extract_bearer_token(auth_header);
    if (token.empty())
    {
        send_json(res, 401, R"({"error":"Nicht autorisiert"})");
        return;
    }
    TokenClaims claims;
    try
    {
        claims = validate_token(token);
    }
    catch (std::exception &e)
    {
        send_unauthorized(res, e);
        return;
    }

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 401, R"({"error":"Benutzer nicht gefunden"})");
        return;
    }

    auto perm = db.get_role_permission(current_user->role);
    if (!is_admin(*current_user) && (!perm || perm->event_publish_scope == "none"))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    std::string activity_id{req->getParameter(0)};

    auto activity = db.get_activity_by_id(activity_id);
    if (!activity)
    {
        send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
        return;
    }
    if (!is_admin(*current_user) &&
        (!perm || !can_publish_event(*perm, *current_user, *activity, claims.email)))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung für diese Aktivität"})");
        return;
    }

    std::string user_id = current_user->id;

    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, activity_id, user_id, current_user = *current_user,
                 permission = perm, activity = *activity, email = claims.email, &db](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        std::string title    = j.value("title", "");
        std::string body_html = j.value("body_html", "");
        if (j.contains("department") && !j["department"].is_null() && !j["department"].is_string()) {
            send_json(res, 400, R"({"error":"department muss Text oder null sein"})");
            return;
        }
        const std::string selected_department = j.contains("department") && j["department"].is_string()
            ? j["department"].get<std::string>() : "";
        if (!selected_department.empty() && !is_admin(current_user) &&
            (!permission || !can_use_activity_department(
                *permission, current_user, activity, permission->event_publish_scope,
                email, selected_department))) {
            send_json(res, 403, R"({"error":"Keine Berechtigung für diese Stufe"})");
            return;
        }
        const std::string department_context = !selected_department.empty()
            ? selected_department
            : current_user.department.value_or(
                activity.departments.size() == 1 ? activity.departments.front() : "");

        if (title.empty()) {
            send_json(res, 400, R"({"error":"Titel erforderlich"})");
            return;
        }

        try {
            auto pub = db.upsert_event_publication(activity_id, user_id, title, body_html);
            if (!pub) {
                send_json(res, 500, R"({"error":"Datenbankfehler"})");
                return;
            }

            // ── WordPress / EventON sync ──────────────────────────────
            if (wp_configured(db)) {
                auto time = eventon_time_window(activity.date, activity.start_time, activity.end_time);
                std::string location = activity.location;
                std::string department = department_context;

                if (!time) {
                    audit_mark_uncertain(res);
                    fprintf(stderr, "[wp_client] activity=%s has no valid date/time; website not updated\n",
                            activity_id.c_str());
                } else if (!pub->wp_event_id.empty()) {
                    auto wp = wp_update_event(pub->wp_event_id, title, body_html, *time, location, department, db);
                    if (!wp || !wp->time_saved)
                        audit_mark_uncertain(res);
                    if (!wp)
                        fprintf(stderr, "[wp_client] update failed for wp_event_id=%s\n", pub->wp_event_id.c_str());
                } else {
                    auto wp = wp_create_event(title, body_html, *time, location, department, db);
                    if (wp) {
                        db.update_event_publication_wp_id(activity_id, wp->wp_event_id);
                        pub->wp_event_id = wp->wp_event_id;
                        if (!wp->time_saved)
                            audit_mark_uncertain(res);
                    } else {
                        audit_mark_uncertain(res);
                        fprintf(stderr, "[wp_client] create failed for activity=%s\n", activity_id.c_str());
                    }
                }
            }

            send_json(res, 200, event_publication_to_json(*pub).dump());
        } catch (std::exception& e) {
            send_internal_error(res, "handler", e);
        } });
}

// ---- DELETE /activities/:id/event-publication --------------------------------

void handle_delete_event_publication(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 401, R"({"error":"Benutzer nicht gefunden"})");
        return;
    }

    auto perm = db.get_role_permission(current_user->role);
    if (!is_admin(*current_user) && (!perm || perm->event_publish_scope == "none"))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    std::string activity_id{req->getParameter(0)};

    // Scope check: own / own_dept requires checking the activity
    if (!is_admin(*current_user) && perm && perm->event_publish_scope != "all")
    {
        auto activity = db.get_activity_by_id(activity_id);
        if (!activity)
        {
            send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
            return;
        }
        if (!can_publish_event(*perm, *current_user, *activity, current_user->email))
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung für diese Aktivität"})");
            return;
        }
    }

    // Delete WordPress event if it exists
    if (wp_configured(db))
    {
        auto pub = db.get_event_publication(activity_id);
        if (pub && !pub->wp_event_id.empty())
        {
            if (!wp_delete_event(pub->wp_event_id, db))
            {
                audit_mark_uncertain(res);
                fprintf(stderr, "[wp_client] delete failed for wp_event_id=%s\n", pub->wp_event_id.c_str());
            }
        }
    }

    db.delete_event_publication(activity_id);
    send_json(res, 204, "");
}

// ---- POST /send-mail --------------------------------------------------------

void handle_post_send_mail(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string auth_header{req->getHeader("authorization")};
    std::string token = extract_bearer_token(auth_header);
    if (token.empty())
    {
        send_json(res, 401, R"({"error":"Nicht autorisiert"})");
        return;
    }
    TokenClaims claims;
    try
    {
        claims = validate_token(token);
    }
    catch (std::exception &e)
    {
        send_unauthorized(res, e);
        return;
    }

    auto current_user = resolve_user(db, claims);

    // Permission check: mail_send_scope
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto perm_check = db.get_role_permission(current_user->role);
    if (!is_admin(*current_user) && (!perm_check || perm_check->mail_send_scope == "none"))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, token, &db, &wm, current_user](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        std::string subject     = j.value("subject", "");
        std::string body_html   = j.value("body", "");
        std::string from_email  = j.value("from", "");
        std::string graph_token = j.value("access_token", "");
        std::string activity_id = j.value("activity_id", "");
        if (j.contains("department") && !j["department"].is_null() && !j["department"].is_string()) {
            send_json(res, 400, R"({"error":"department muss Text oder null sein"})");
            return;
        }
        const std::string selected_department = j.contains("department") && j["department"].is_string()
            ? j["department"].get<std::string>() : "";

        if (subject.empty() || body_html.empty() || graph_token.empty()) {
            send_json(res, 400, R"({"error":"subject, body and access_token are required"})");
            return;
        }

        if (!activity_id.empty()) {
            try {
                if (!can_send_mail_for_activity_id(db, *current_user, activity_id, current_user->email)) {
                    send_json(res, 403, R"({"error":"Keine Berechtigung für diese Aktivität"})");
                    return;
                }
                if (!selected_department.empty()) {
                    auto activity = db.get_activity_by_id(activity_id);
                    auto permission = db.get_role_permission(current_user->role);
                    if (!activity) {
                        send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
                        return;
                    }
                    if (!is_admin(*current_user) && (!permission || !can_use_activity_department(
                            *permission, *current_user, *activity, permission->mail_send_scope,
                            current_user->email, selected_department))) {
                        send_json(res, 403, R"({"error":"Keine Berechtigung für diese Stufe"})");
                        return;
                    }
                }
            } catch (const std::exception &e) {
                send_internal_error(res, "send-mail permission", e);
                return;
            }
        }

        std::vector<std::string> to_emails;
        if (j.contains("to") && j["to"].is_array()) {
            for (auto& e : j["to"]) {
                if (e.is_string() && !e.get<std::string>().empty())
                    to_emails.push_back(e.get<std::string>());
            }
        }
        if (to_emails.empty()) {
            send_json(res, 400, R"({"error":"at least one recipient required"})");
            return;
        }

        std::vector<std::string> cc_emails;
        if (j.contains("cc") && j["cc"].is_array()) {
            for (auto& e : j["cc"]) {
                if (e.is_string() && !e.get<std::string>().empty())
                    cc_emails.push_back(e.get<std::string>());
            }
        }

        try {
            audit_activity_resource(res, activity_id);
            bool ok = db.send_mail(graph_token, from_email, to_emails, cc_emails, subject, body_html);
            if (ok) {
                audit_record_change(res, nullptr, {{"recipient_count", to_emails.size()}, {"cc_count", cc_emails.size()}, {"status", "sent"}});
                // Log sent mail if activity_id was provided
                if (!activity_id.empty()) {
                    std::string sender_id = current_user ? current_user->id : "";
                    std::string sender_email = current_user ? current_user->email : from_email;
                    db.log_sent_mail(activity_id, sender_id, sender_email, to_emails, cc_emails, subject, body_html);
                    db.delete_mail_draft(activity_id);

                    auto activity = db.get_activity_by_id(activity_id);
                    if (activity && current_user) {
                        auto users = db.list_users();
                        for (const auto &u : users) {
                            if (u.id == current_user->id)
                                continue;

                            std::string link = activity_absolute_link(db, activity->id);
                            std::string date_short = format_date_ddmmyyyy(activity->date);
                            std::string recipients_text = join_display(to_emails);
                            std::string cc_text = join_display(cc_emails);
                            nlohmann::json payload = {
                                {"activity_id", activity->id},
                                {"activity_title", activity->title},
                                {"activity_date", activity->date},
                                {"activity_date_display", date_short},
                                {"activity_department", activity->departments.size() == 1
                                    ? nlohmann::json(activity->departments.front()) : nlohmann::json(nullptr)},
                                {"activity_departments", activity->departments},
                                {"mail_subject", subject},
                                {"mail_body_html", body_html},
                                {"to", to_emails},
                                {"cc", cc_emails},
                                {"recipients", to_emails},
                                {"notification_recipient_name", u.display_name},
                                {"notification_recipient_email", u.email},
                                {"triggered_by_name", current_user->display_name},
                                {"triggered_by_email", current_user->email},
                                {"activity_url", link}
                            };

                            bool is_own_activity = contains_name_ci(activity->responsible, u.display_name);
                            bool is_same_department = u.department &&
                                std::find(activity->departments.begin(), activity->departments.end(), *u.department) != activity->departments.end();

                            if (is_own_activity && u.notify_mail_own_activity) {
                                NotificationContent content{
                                    .category = "mail_own_activity",
                                    .title = "Mail für deine Aktivität versendet",
                                    .message = "Mail zu \"" + activity->title + "\" wurde am " + date_short + " versendet. Empfänger: " + recipients_text + (cc_emails.empty() ? "" : ("; CC: " + cc_text)),
                                    .link = link,
                                    .payload = payload,
                                    .mail_subject = "[DPWeb] Mail für deine Aktivität: " + activity->title,
                                    .mail_body_html = "<p><strong>" + current_user->display_name + "</strong> hat eine Mail für deine Aktivität versendet.</p>"
                                        "<p><strong>Aktivität:</strong> <a href=\"" + link + "\">" + activity->title + "</a><br/>"
                                        "<strong>Datum:</strong> " + date_short + "<br/>"
                                        "<strong>Ausgelöst von:</strong> " + current_user->display_name + " (" + current_user->email + ")</p>"
                                        "<p><strong>Empfänger:</strong> " + recipients_text + (cc_emails.empty() ? "" : ("<br/><strong>CC:</strong> " + cc_text)) + "</p>"
                                        "<p><strong>Betreff:</strong> " + subject + "</p>"
                                        "<hr/>" + body_html +
                                        "<p>Die Aktivität ist direkt im Titel verlinkt.</p>",
                                };
                                deliver_notification(db, wm, u, content, {current_user->email, graph_token});
                            }

                            else if (is_same_department && u.notify_mail_department) {
                                NotificationContent content{
                                    .category = "mail_department",
                                    .title = "Mail in deiner Stufe versendet",
                                    .message = "Mail zu \"" + activity->title + "\" in deiner Stufe wurde am " + date_short + " versendet. Empfänger: " + recipients_text + (cc_emails.empty() ? "" : ("; CC: " + cc_text)),
                                    .link = link,
                                    .payload = payload,
                                    .mail_subject = "[DPWeb] Mail in deiner Stufe: " + activity->title,
                                    .mail_body_html = "<p><strong>" + current_user->display_name + "</strong> hat eine Mail in deiner Stufe versendet.</p>"
                                        "<p><strong>Aktivität:</strong> <a href=\"" + link + "\">" + activity->title + "</a><br/>"
                                        "<strong>Datum:</strong> " + date_short + "<br/>"
                                        "<strong>Ausgelöst von:</strong> " + current_user->display_name + " (" + current_user->email + ")</p>"
                                        "<p><strong>Empfänger:</strong> " + recipients_text + (cc_emails.empty() ? "" : ("<br/><strong>CC:</strong> " + cc_text)) + "</p>"
                                        "<p><strong>Betreff:</strong> " + subject + "</p>"
                                        "<hr/>" + body_html +
                                        "<p>Die Aktivität ist direkt im Titel verlinkt.</p>",
                                };
                                deliver_notification(db, wm, u, content, {current_user->email, graph_token});
                            }
                        }
                    }
                }
                send_json(res, 200, R"({"status":"sent"})");
            } else {
                send_json(res, 502, R"({"error":"Failed to send mail via Microsoft Graph"})");
            }
        } catch (std::exception& e) {
            send_internal_error(res, "handler", e);
        } });
}

// ─── GET /activities/:id/sent-mails ──────────────────────────────────────────

void handle_get_sent_mails(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    // Permission check: user must be able to read the activity
    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto activity = db.get_activity_by_id(activity_id);
    if (!activity)
    {
        send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
        return;
    }
    auto perm = db.get_role_permission(current_user->role);
    auto dept_access = db.list_role_dept_access(current_user->role);
    if (!perm || !can_read_activity(*perm, *current_user, dept_access, *activity))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    auto mails = db.list_sent_mails(activity_id);

    nlohmann::json arr = nlohmann::json::array();
    for (auto &m : mails)
    {
        nlohmann::json to_arr = nlohmann::json::array();
        for (auto &e : m.to_emails)
            to_arr.push_back(e);
        nlohmann::json cc_arr = nlohmann::json::array();
        for (auto &e : m.cc_emails)
            cc_arr.push_back(e);

        arr.push_back({
            {"id", m.id},
            {"activity_id", m.activity_id},
            {"sender_id", m.sender_id},
            {"sender_email", m.sender_email},
            {"to_emails", to_arr},
            {"cc_emails", cc_arr},
            {"subject", m.subject},
            {"body_html", m.body_html},
            {"sent_at", m.sent_at},
        });
    }
    send_json(res, 200, arr.dump());
}

// ─── GET /activities/:id/mail-draft ──────────────────────────────────────────

void handle_get_mail_draft(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto activity = db.get_activity_by_id(activity_id);
    if (!activity)
    {
        send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
        return;
    }
    if (!can_send_mail_for_activity_id(db, *current_user, activity_id, claims.email))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    auto draft = db.get_mail_draft(activity_id);
    if (!draft)
    {
        send_json(res, 404, R"({"error":"Kein Entwurf vorhanden"})");
        return;
    }

    nlohmann::json recip_arr = nlohmann::json::array();
    for (auto &r : draft->recipients)
        recip_arr.push_back(r);
    nlohmann::json cc_arr = nlohmann::json::array();
    for (auto &c : draft->cc)
        cc_arr.push_back(c);

    nlohmann::json j = {
        {"id", draft->id},
        {"activity_id", draft->activity_id},
        {"recipients", recip_arr},
        {"cc", cc_arr},
        {"subject", draft->subject},
        {"body_html", draft->body_html},
        {"updated_by", draft->updated_by},
        {"updated_at", draft->updated_at},
    };
    send_json(res, 200, j.dump());
}

// ─── PUT /activities/:id/mail-draft ──────────────────────────────────────────

void handle_put_mail_draft(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    if (!can_send_mail_for_activity_id(db, *current_user, activity_id, claims.email))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    std::string body_buf;
    res->onData([res, &db, activity_id, user_id = current_user->id,
                 body_buf = std::move(body_buf)](std::string_view data, bool last) mutable
                {
        body_buf.append(data);
        if (!last) return;

        nlohmann::json j;
        try { j = nlohmann::json::parse(body_buf); }
        catch (...)
        {
            send_json(res, 400, R"({"error":"Ungültiges JSON"})");
            return;
        }

        std::vector<std::string> recipients;
        if (j.contains("recipients") && j["recipients"].is_array())
        {
            for (auto &r : j["recipients"])
                if (r.is_string() && !r.get<std::string>().empty())
                    recipients.push_back(r.get<std::string>());
        }
        std::vector<std::string> cc;
        if (j.contains("cc") && j["cc"].is_array())
        {
            for (auto &c : j["cc"])
                if (c.is_string() && !c.get<std::string>().empty())
                    cc.push_back(c.get<std::string>());
        }

        std::string subject = j.value("subject", "");
        std::string body_html = j.value("body_html", "");

        auto draft = db.upsert_mail_draft(activity_id, recipients, cc, subject, body_html, user_id);
        if (!draft)
        {
            send_json(res, 500, R"({"error":"Entwurf konnte nicht gespeichert werden"})");
            return;
        }

        nlohmann::json recip_arr = nlohmann::json::array();
        for (auto &r : draft->recipients)
            recip_arr.push_back(r);
        nlohmann::json cc_arr = nlohmann::json::array();
        for (auto &c : draft->cc)
            cc_arr.push_back(c);

        nlohmann::json out = {
            {"id", draft->id},
            {"activity_id", draft->activity_id},
            {"recipients", recip_arr},
            {"cc", cc_arr},
            {"subject", draft->subject},
            {"body_html", draft->body_html},
            {"updated_by", draft->updated_by},
            {"updated_at", draft->updated_at},
        };
        send_json(res, 200, out.dump()); });

    res->onAborted([]() {});
}

// ─── DELETE /activities/:id/mail-draft ───────────────────────────────────────

void handle_delete_mail_draft(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    if (!can_send_mail_for_activity_id(db, *current_user, activity_id, claims.email))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    db.delete_mail_draft(activity_id);
    send_json(res, 200, R"({"ok":true})");
}

// ─── GET /activities/:id/form-draft ─────────────────────────────────────────

void handle_get_form_draft(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    if (!can_manage_form_for_activity_id(db, *current_user, activity_id, claims.email))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto activity = db.get_activity_by_id(activity_id);
    if (!activity)
    {
        send_json(res, 404, R"({"error":"Aktivität nicht gefunden"})");
        return;
    }

    auto draft = db.get_form_draft(activity_id);
    if (!draft)
    {
        send_json(res, 404, R"({"error":"Kein Entwurf vorhanden"})");
        return;
    }

    nlohmann::json questions;
    try
    {
        questions = nlohmann::json::parse(draft->questions_json);
    }
    catch (...)
    {
        questions = nlohmann::json::array();
    }

    nlohmann::json j = {
        {"id", draft->id},
        {"activity_id", draft->activity_id},
        {"form_type", draft->form_type},
        {"title", draft->title},
        {"questions", questions},
        {"updated_by", draft->updated_by},
        {"updated_at", draft->updated_at},
    };
    send_json(res, 200, j.dump());
}

// ─── PUT /activities/:id/form-draft ─────────────────────────────────────────

void handle_put_form_draft(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    if (!can_manage_form_for_activity_id(db, *current_user, activity_id, claims.email))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    std::string body_buf;
    res->onData([res, &db, activity_id, user_id = current_user->id,
                 body_buf = std::move(body_buf)](std::string_view data, bool last) mutable
                {
        body_buf.append(data);
        if (!last) return;

        nlohmann::json j;
        try { j = nlohmann::json::parse(body_buf); }
        catch (...)
        {
            send_json(res, 400, R"({"error":"Ungültiges JSON"})");
            return;
        }

        std::string form_type = j.value("form_type", "registration");
        std::string title = j.value("title", "");
        std::string questions_json = "[]";
        if (j.contains("questions") && j["questions"].is_array())
            questions_json = j["questions"].dump();

        auto draft = db.upsert_form_draft(activity_id, form_type, title, questions_json, user_id);
        if (!draft)
        {
            send_json(res, 500, R"({"error":"Entwurf konnte nicht gespeichert werden"})");
            return;
        }

        nlohmann::json questions;
        try
        {
            questions = nlohmann::json::parse(draft->questions_json);
        }
        catch (...)
        {
            questions = nlohmann::json::array();
        }

        nlohmann::json out = {
            {"id", draft->id},
            {"activity_id", draft->activity_id},
            {"form_type", draft->form_type},
            {"title", draft->title},
            {"questions", questions},
            {"updated_by", draft->updated_by},
            {"updated_at", draft->updated_at},
        };
        send_json(res, 200, out.dump()); });

    res->onAborted([]() {});
}

// ─── DELETE /activities/:id/form-draft ───────────────────────────────────────

void handle_delete_form_draft(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;

    std::string activity_id{req->getParameter("id")};

    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    if (!can_manage_form_for_activity_id(db, *current_user, activity_id, claims.email))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    db.delete_form_draft(activity_id);
    send_json(res, 200, R"({"ok":true})");
}

// ─── GitHub API helpers ───────────────────────────────────────────────────────

static size_t github_write_cb(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto *buf = static_cast<std::string *>(userdata);
    buf->append(ptr, size * nmemb);
    return size * nmemb;
}

static std::pair<long, std::string> github_post_issue(
    const std::string &token,
    const std::string &repo,
    const std::string &body_json)
{
    const std::string url = "https://api.github.com/repos/" + repo + "/issues";
    std::string response;

    CURL *curl = curl_easy_init();
    if (!curl)
        throw std::runtime_error("curl_easy_init failed");

    struct curl_slist *headers = nullptr;
    std::string auth_hdr = "Authorization: Bearer " + token;
    headers = curl_slist_append(headers, auth_hdr.c_str());
    headers = curl_slist_append(headers, "Accept: application/vnd.github+json");
    headers = curl_slist_append(headers, "X-GitHub-Api-Version: 2022-11-28");
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, "User-Agent: DPW-BugReport/1.0");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_json.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, github_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);

    CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK)
        throw std::runtime_error(std::string("GitHub API call failed: ") + curl_easy_strerror(rc));

    return {status, response};
}

// ─── POST /bug-report ─────────────────────────────────────────────────────────

void handle_post_bug_report(HttpRes *res, HttpReq *req, Database &db)
{
    std::string github_token = app_config::get_or(db, app_config::kGitHubToken, "");
    if (github_token.empty())
    {
        send_json(res, 503, R"({"error":"Bug report service not configured"})");
        return;
    }
    std::string github_repo = app_config::get_or(db, app_config::kGitHubRepo, "reicham2/DPW");

    std::string auth_header{req->getHeader("authorization")};
    std::string token = extract_bearer_token(auth_header);
    if (token.empty())
    {
        send_json(res, 401, R"({"error":"Nicht autorisiert"})");
        return;
    }
    TokenClaims claims;
    try
    {
        claims = validate_token(token);
    }
    catch (std::exception &e)
    {
        send_unauthorized(res, e);
        return;
    }

    auto current_user = resolve_user(db, claims);

    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, github_token, github_repo, current_user](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded())
        {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        std::string description = str_field(j, "description");
        std::string url         = str_field(j, "url");
        std::string user_agent  = str_field(j, "userAgent");
        auto debug_info         = j.contains("debugInfo") ? j["debugInfo"] : nlohmann::json{};

        if (description.empty())
        {
            send_json(res, 400, R"({"error":"description is required"})");
            return;
        }

        // Title: first 80 chars of description
        std::string title = "Bug Report: " + description.substr(0, 80);
        if (description.size() > 80) title += "...";

        // Reporter info
        std::string reporter = current_user
            ? current_user->display_name + " (" + current_user->email + ")"
            : "Unbekannt";

        // Timestamp
        std::time_t now = std::time(nullptr);
        char ts_buf[32];
        std::strftime(ts_buf, sizeof(ts_buf), "%Y-%m-%d %H:%M UTC", std::gmtime(&now));

        std::string body =
            "## Beschreibung\n\n" + description +
            "\n\n---\n"
            "**Gemeldet von:** " + reporter + "  \n"
            "**URL:** " + url + "  \n"
            "**Browser:** " + user_agent + "  \n"
            "**Zeitpunkt:** " + ts_buf;

        // ─── Debug info section ──────────────────────────────────────
        if (!debug_info.is_null() && debug_info.is_object())
        {
            body += "\n\n---\n<details>\n<summary>Debug-Informationen</summary>\n\n";

            // Session
            body += "### Session\n";
            body += "- **Report Timestamp:** " + debug_info.value("timestamp", "") + "\n";
            body += "- **Session Start:** " + debug_info.value("sessionStart", "") + "\n";
            int dur = debug_info.value("sessionDuration", 0);
            body += "- **Session Duration:** " + std::to_string(dur / 60) + "m " + std::to_string(dur % 60) + "s\n\n";

            // Route
            if (debug_info.contains("route") && debug_info["route"].is_object())
            {
                auto &r = debug_info["route"];
                body += "### Route\n";
                body += "- **Path:** `" + r.value("path", "") + "`\n";
                body += "- **Full Path:** `" + r.value("fullPath", "") + "`\n";
                if (r.contains("params") && !r["params"].empty())
                    body += "- **Params:** `" + r["params"].dump() + "`\n";
                if (r.contains("query") && !r["query"].empty())
                    body += "- **Query:** `" + r["query"].dump() + "`\n";
                body += "\n";
            }

            // User context
            if (debug_info.contains("user") && debug_info["user"].is_object())
            {
                auto &u = debug_info["user"];
                body += "### User\n";
                body += "- **ID:** " + u.value("id", "?") + "\n";
                body += "- **Email:** " + u.value("email", "?") + "\n";
                body += "- **Role:** " + u.value("role", "?") + "\n";
                body += "- **Department:** " + u.value("department", "null") + "\n\n";
            }

            // Viewport
            if (debug_info.contains("viewport") && debug_info["viewport"].is_object())
            {
                auto &v = debug_info["viewport"];
                body += "### Viewport & Device\n";
                body += "- **Window:** " + std::to_string(v.value("width", 0)) + " × " + std::to_string(v.value("height", 0)) + "\n";
                body += "- **Screen:** " + std::to_string(v.value("screenWidth", 0)) + " × " + std::to_string(v.value("screenHeight", 0)) + "\n";
                body += "- **DPR:** " + std::to_string(v.value("devicePixelRatio", 1.0)) + "\n";
                body += "- **Orientation:** " + v.value("orientation", "?") + "\n";
            }
            if (debug_info.contains("inputCapabilities") && debug_info["inputCapabilities"].is_object())
            {
                auto &ic = debug_info["inputCapabilities"];
                body += "- **Touch Points:** " + std::to_string(ic.value("touchPoints", 0)) + "\n";
                body += "- **Pointer:** " + ic.value("pointerType", "?") + "\n";
            }
            body += "\n";

            // DOM
            if (debug_info.contains("dom") && debug_info["dom"].is_object())
            {
                auto &d = debug_info["dom"];
                body += "### DOM\n";
                body += "- **Element Count:** " + std::to_string(d.value("elementCount", 0)) + "\n";
                body += "- **Body Scroll Height:** " + std::to_string(d.value("bodyScrollHeight", 0)) + " px\n";
                if (d.contains("activeElement") && d["activeElement"].is_string())
                    body += "- **Active Element:** `" + d.value("activeElement", "") + "`\n";
                body += "\n";
            }

            // WebSocket
            if (debug_info.contains("webSocket") && debug_info["webSocket"].is_object())
            {
                auto &w = debug_info["webSocket"];
                body += "### WebSocket\n";
                body += "- **Connected:** " + std::string(w.value("connected", false) ? "ja" : "nein") + "\n";
                body += "- **Ready State:** " + std::to_string(w.value("readyState", -1)) + "\n";
                body += "- **Connect Count:** " + std::to_string(w.value("connectCount", 0)) + "\n";
                body += "- **Disconnect Count:** " + std::to_string(w.value("disconnectCount", 0)) + "\n";
                body += "- **Messages Received:** " + std::to_string(w.value("messageCount", 0)) + "\n";
                if (w.contains("lastMessageAt") && w["lastMessageAt"].is_string())
                    body += "- **Last Message:** " + w.value("lastMessageAt", "") + "\n";
                if (w.contains("lastError") && w["lastError"].is_string())
                    body += "- **Last Error:** " + w.value("lastError", "") + "\n";
                body += "- **Registered:** " + std::string(w.value("registered", false) ? "ja" : "nein") + "\n\n";
            }

            // Performance
            if (debug_info.contains("performance") && debug_info["performance"].is_object())
            {
                auto &p = debug_info["performance"];
                body += "### Performance\n";
                body += "- **DOM Content Loaded:** " + std::to_string(p.value("domContentLoaded", 0)) + " ms\n";
                body += "- **Load Complete:** " + std::to_string(p.value("loadComplete", 0)) + " ms\n";
                body += "- **Redirect Count:** " + std::to_string(p.value("redirectCount", 0)) + "\n\n";
            }

            // Memory
            if (debug_info.contains("memory") && debug_info["memory"].is_object())
            {
                auto &m = debug_info["memory"];
                body += "### Memory\n";
                long used = m.value("usedJSHeapSize", 0L);
                long total = m.value("totalJSHeapSize", 0L);
                long limit = m.value("jsHeapSizeLimit", 0L);
                body += "- **Used:** " + std::to_string(used / 1048576) + " MB\n";
                body += "- **Total:** " + std::to_string(total / 1048576) + " MB\n";
                body += "- **Limit:** " + std::to_string(limit / 1048576) + " MB\n\n";
            }

            // Connection
            if (debug_info.contains("connection") && debug_info["connection"].is_object())
            {
                auto &c = debug_info["connection"];
                body += "### Connection\n";
                body += "- **Type:** " + c.value("effectiveType", "?") + "\n";
                body += "- **Downlink:** " + std::to_string(c.value("downlink", 0.0)) + " Mbps\n";
                body += "- **RTT:** " + std::to_string(c.value("rtt", 0)) + " ms\n";
                body += "- **Save Data:** " + std::string(c.value("saveData", false) ? "ja" : "nein") + "\n\n";
            }

            // Misc
            body += "### Environment\n";
            body += "- **Language:** " + debug_info.value("language", "?") + "\n";
            if (debug_info.contains("languages") && debug_info["languages"].is_array())
                body += "- **Languages:** " + debug_info["languages"].dump() + "\n";
            body += "- **Platform:** " + debug_info.value("platform", "?") + "\n";
            body += "- **CPU Cores:** " + std::to_string(debug_info.value("hardwareConcurrency", 0)) + "\n";
            body += "- **Online:** " + std::string(debug_info.value("online", true) ? "ja" : "nein") + "\n";
            body += "- **Cookies:** " + std::string(debug_info.value("cookiesEnabled", true) ? "ja" : "nein") + "\n";
            if (debug_info.contains("referrer") && debug_info["referrer"].is_string())
                body += "- **Referrer:** " + debug_info.value("referrer", "") + "\n";
            body += "- **Document Title:** " + debug_info.value("documentTitle", "") + "\n";
            if (debug_info.contains("localStorage") && debug_info["localStorage"].is_object())
            {
                body += "- **localStorage Count:** " + std::to_string(debug_info["localStorage"].value("count", 0)) + "\n";
                if (debug_info["localStorage"].contains("keys") && debug_info["localStorage"]["keys"].is_array())
                    body += "- **localStorage Keys:** " + debug_info["localStorage"]["keys"].dump() + "\n";
            }
            body += "\n";

            // Breadcrumbs (user interaction trace)
            if (debug_info.contains("breadcrumbs") && debug_info["breadcrumbs"].is_array() && !debug_info["breadcrumbs"].empty())
            {
                body += "### User Interaction Trace\n```\n";
                for (auto &entry : debug_info["breadcrumbs"])
                {
                    body += "[" + entry.value("timestamp", "") + "] "
                          + entry.value("type", "?") + ": "
                          + entry.value("message", "") + "\n";
                }
                body += "```\n\n";
            }

            // All API requests
            if (debug_info.contains("recentApiRequests") && debug_info["recentApiRequests"].is_array() && !debug_info["recentApiRequests"].empty())
            {
                body += "### Recent API Requests\n```\n";
                for (auto &entry : debug_info["recentApiRequests"])
                {
                    body += "[" + entry.value("timestamp", "") + "] "
                          + entry.value("method", "?") + " " + entry.value("url", "?")
                          + " → " + std::to_string(entry.value("status", 0))
                          + " (" + std::to_string(entry.value("duration", 0)) + " ms)\n";
                }
                body += "```\n\n";
            }

            // Console errors/warnings
            if (debug_info.contains("recentConsole") && debug_info["recentConsole"].is_array() && !debug_info["recentConsole"].empty())
            {
                body += "### Console Errors/Warnings\n```\n";
                for (auto &entry : debug_info["recentConsole"])
                {
                    body += "[" + entry.value("level", "?") + " " + entry.value("timestamp", "") + "] "
                          + entry.value("message", "") + "\n";
                    if (entry.contains("stack") && entry["stack"].is_string() && !entry["stack"].empty())
                        body += "  Stack: " + entry.value("stack", "") + "\n";
                }
                body += "```\n\n";
            }

            // JS errors
            if (debug_info.contains("recentJsErrors") && debug_info["recentJsErrors"].is_array() && !debug_info["recentJsErrors"].empty())
            {
                body += "### Uncaught JS Errors\n```\n";
                for (auto &entry : debug_info["recentJsErrors"])
                {
                    if (entry.is_string())
                        body += entry.get<std::string>() + "\n";
                }
                body += "```\n\n";
            }

            // Resource errors
            if (debug_info.contains("recentResourceErrors") && debug_info["recentResourceErrors"].is_array() && !debug_info["recentResourceErrors"].empty())
            {
                body += "### Failed Resources\n```\n";
                for (auto &entry : debug_info["recentResourceErrors"])
                {
                    if (entry.is_string())
                        body += entry.get<std::string>() + "\n";
                }
                body += "```\n\n";
            }

            body += "</details>";
        }

        nlohmann::json issue_payload = {
            {"title", title},
            {"body", body},
            {"labels", nlohmann::json::array({"User-Bug"})}
        };

        try
        {
            auto [create_status, create_resp] = github_post_issue(github_token, github_repo, issue_payload.dump());

            if (create_status != 201)
            {
                send_json(res, 502, nlohmann::json{
                    {"error", "GitHub API Fehler: " + std::to_string(create_status)}
                }.dump());
                return;
            }

            auto resp_j = nlohmann::json::parse(create_resp, nullptr, false);
            std::string issue_url = resp_j.value("html_url", "");
            send_json(res, 200, nlohmann::json{{"issue_url", issue_url}}.dump());
        }
        catch (std::exception &e)
        {
            send_internal_error(res, "handler", e);
        } });
}
