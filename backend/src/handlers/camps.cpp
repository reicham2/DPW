#include "handlers/handlers.hpp"
#include "handlers/handler_deps.hpp"
#include "infra/audit.hpp"
#include "utils/camp_validation.hpp"

// Camp planning API (served to camp.<domain>). Access is per camp: members have
// the roles manager/member/guest, users of the camp's department read as guests
// and admins manage every camp (see camp_effective_role).

namespace
{
    struct CampContext
    {
        UserRecord user;
        std::string camp_id;
        std::string role;
    };

    template <typename Fn>
    void read_json_body(HttpRes *res, Fn &&fn)
    {
        auto buf = std::make_shared<std::string>();
        res->onAborted([] {});
        res->onData([res, buf, fn = std::forward<Fn>(fn)](std::string_view chunk, bool last) mutable
                    {
            buf->append(chunk.data(), chunk.size());
            if (buf->size() > 2 * 1024 * 1024) {
                if (last) send_json(res, 413, R"({"error":"Anfrage ist zu gross"})");
                return;
            }
            if (!last) return;
            auto j = nlohmann::json::parse(*buf, nullptr, false);
            if (!j.is_object()) { send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})"); return; }
            fn(j); });
    }

    nlohmann::json error_json(const std::string &message) { return {{"error", message}}; }

    std::optional<UserRecord> require_user(HttpRes *res, HttpReq *req, Database &db)
    {
        TokenClaims claims;
        if (!require_auth(res, req, claims))
            return std::nullopt;
        auto user = resolve_user(db, claims);
        if (!user)
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return user;
    }

    // Authenticates and checks the camp role synchronously (before the body is read).
    std::optional<CampContext> require_camp(HttpRes *res, HttpReq *req, Database &db,
                                            const std::string &camp_id, const char *need)
    {
        auto user = require_user(res, req, db);
        if (!user)
            return std::nullopt;
        if (!is_uuid(camp_id))
        {
            send_json(res, 404, R"({"error":"Lager nicht gefunden"})");
            return std::nullopt;
        }
        auto access = db.get_camp_access(camp_id, user->id);
        const std::string role = access.exists ? camp_effective_role(*user, access.member_role, access.department) : "";
        if (!access.exists || role.empty())
        {
            send_json(res, 404, R"({"error":"Lager nicht gefunden"})");
            return std::nullopt;
        }
        const std::string level = need;
        const bool ok = level == "read"     ? camp_role_can_read(role)
                        : level == "edit"   ? camp_role_can_edit(role)
                                            : camp_role_can_manage(role);
        if (!ok)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return std::nullopt;
        }
        return CampContext{*user, camp_id, role};
    }

    void notify_camp_changed(Database &db, WebSocketManager &wm, const std::string &camp_id, const std::string &by)
    {
        try
        {
            nlohmann::json msg = {{"event", "camp_changed"}, {"camp_id", camp_id}, {"by", by}};
            wm.send_to_user_ids(db.camp_audience_user_ids(camp_id), msg.dump());
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "[camps] live update failed: %s\n", e.what());
        }
    }

    // All referenced ids must belong to the same camp.
    bool refs_belong_to_camp(Database &db, const std::string &camp_id, const std::vector<CampRef> &refs)
    {
        for (const auto &ref : refs)
            if (db.camp_get_row(ref.table, camp_id, ref.id).is_null())
                return false;
        return true;
    }

    // Schedule entries and their period: offsets must stay inside the period's days.
    std::optional<std::string> check_entry_in_period(Database &db, const std::string &camp_id,
                                                     const nlohmann::json &entry)
    {
        if (!entry.is_object() || !entry.contains("period_id"))
            return std::nullopt;
        auto period = db.camp_get_row("camp_periods", camp_id, entry["period_id"].get<std::string>());
        if (period.is_null())
            return "Lagerabschnitt ist ungültig";
        const int days = camp_period_days(period.value("start_date", ""), period.value("end_date", ""));
        const long long end = entry.value("end_offset", 0LL);
        const long long start = entry.value("start_offset", 0LL);
        if (end <= start)
            return "Das Ende muss nach dem Beginn liegen";
        if (days < 1 || end > static_cast<long long>(days) * 1440)
            return "Der Programmblock liegt ausserhalb des Lagerabschnitts";
        return std::nullopt;
    }

    std::vector<std::string> string_ids(const nlohmann::json &v, bool &ok)
    {
        std::vector<std::string> ids;
        ok = v.is_array() && v.size() <= 200;
        if (!ok)
            return ids;
        for (const auto &id : v)
        {
            if (!id.is_string() || !is_uuid(id.get<std::string>()))
            {
                ok = false;
                return {};
            }
            ids.push_back(id.get<std::string>());
        }
        return ids;
    }

    bool valid_member_role(const nlohmann::json &v)
    {
        return v.is_string() && (v == "manager" || v == "member" || v == "guest");
    }
} // namespace

// ---- GET /camps -------------------------------------------------------------

void handle_get_camps(HttpRes *res, HttpReq *req, Database &db)
{
    auto user = require_user(res, req, db);
    if (!user)
        return;
    try
    {
        auto camps = db.list_camps_for_user(user->id, user->department, is_admin(*user));
        for (auto &c : camps)
        {
            std::optional<std::string> member_role;
            if (c["member_role"].is_string())
                member_role = c["member_role"].get<std::string>();
            std::optional<std::string> dept;
            if (c["department"].is_string())
                dept = c["department"].get<std::string>();
            c["my_role"] = camp_effective_role(*user, member_role, dept);
            c.erase("member_role");
        }
        send_json(res, 200, camps.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
    }
}

// ---- POST /camps ------------------------------------------------------------

void handle_post_camp(HttpRes *res, HttpReq *req, Database &db)
{
    auto user = require_user(res, req, db);
    if (!user)
        return;
    read_json_body(res, [res, &db, user = *user](const nlohmann::json &body)
                   {
        auto camp = validate_camp_fields("camp", body, true);
        if (camp.error) { send_json(res, 400, error_json(*camp.error).dump()); return; }
        auto period = validate_camp_fields("periods", body.value("period", nlohmann::json::object()), true);
        if (period.error) { send_json(res, 400, error_json(*period.error).dump()); return; }
        try {
            std::optional<std::string> dept;
            if (camp.fields.contains("department") && camp.fields["department"].is_string())
                dept = camp.fields["department"].get<std::string>();
            const std::string id = db.create_camp(
                camp.fields["title"], camp.fields.value("short_title", ""), camp.fields.value("motto", ""), dept,
                user.id, period.fields.value("description", ""), period.fields["start_date"], period.fields["end_date"]);
            nlohmann::json rest = camp.fields;
            for (const char *k : {"title", "short_title", "motto", "department"}) rest.erase(k);
            if (!rest.empty()) db.camp_update("camps", id, id, rest);
            auto full = db.get_camp_full(id);
            full["my_role"] = "manager";
            audit_record_change(res, nullptr, full["camp"]);
            send_json(res, 201, full.dump());
        } catch (const CampConstraintError &) {
            send_json(res, 400, R"json({"error":"Ungültige Angaben (z. B. unbekannte Stufe)"})json");
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

// ---- GET /camps/:id ---------------------------------------------------------

void handle_get_camp(HttpRes *res, HttpReq *req, Database &db)
{
    std::string camp_id{req->getParameter(0)};
    try
    {
        auto ctx = require_camp(res, req, db, camp_id, "read");
        if (!ctx)
            return;
        auto full = db.get_camp_full(camp_id);
        full["my_role"] = ctx->role;
        send_json(res, 200, full.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
    }
}

// ---- PATCH /camps/:id -------------------------------------------------------

void handle_patch_camp(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string camp_id{req->getParameter(0)};
    std::optional<CampContext> ctx;
    try
    {
        ctx = require_camp(res, req, db, camp_id, "manage");
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
        return;
    }
    if (!ctx)
        return;
    read_json_body(res, [res, &db, &wm, ctx = *ctx](const nlohmann::json &body)
                   {
        auto v = validate_camp_fields("camp", body, false);
        if (v.error) { send_json(res, 400, error_json(*v.error).dump()); return; }
        try {
            auto before = db.camp_get_row("camps", ctx.camp_id, ctx.camp_id);
            auto after = db.camp_update("camps", ctx.camp_id, ctx.camp_id, v.fields);
            audit_record_change(res, before, after);
            notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
            send_json(res, 200, after.dump());
        } catch (const CampConstraintError &) {
            send_json(res, 400, R"json({"error":"Ungültige Angaben (z. B. unbekannte Stufe)"})json");
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

// ---- DELETE /camps/:id ------------------------------------------------------

void handle_delete_camp(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string camp_id{req->getParameter(0)};
    try
    {
        auto ctx = require_camp(res, req, db, camp_id, "manage");
        if (!ctx)
            return;
        auto before = db.camp_get_row("camps", camp_id, camp_id);
        auto audience = db.camp_audience_user_ids(camp_id);
        if (!db.delete_camp(camp_id))
        {
            send_json(res, 404, R"({"error":"Lager nicht gefunden"})");
            return;
        }
        audit_record_change(res, before, nullptr);
        nlohmann::json msg = {{"event", "camp_changed"}, {"camp_id", camp_id}, {"by", ctx->user.id}, {"deleted", true}};
        wm.send_to_user_ids(audience, msg.dump());
        send_json(res, 204, "");
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
    }
}

// ---- Members ----------------------------------------------------------------

static void post_camp_member(HttpRes *res, Database &db, WebSocketManager &wm, const CampContext &ctx)
{
    read_json_body(res, [res, &db, &wm, ctx](const nlohmann::json &body)
                   {
        const std::string user_id = body.value("user_id", "");
        const nlohmann::json role = body.value("role", nlohmann::json("member"));
        // A whole department (Stufe) can be added at once.
        if (body.contains("department")) {
            if (!body["department"].is_string() || body["department"].get<std::string>().empty()) {
                send_json(res, 400, R"({"error":"Stufe ist ungültig"})");
                return;
            }
            if (!valid_member_role(role)) { send_json(res, 400, R"({"error":"Rolle ist ungültig"})"); return; }
            const std::string department = body["department"].get<std::string>();
            try {
                const int added = db.add_camp_department_members(ctx.camp_id, department, role.get<std::string>());
                if (added < 0) { send_json(res, 404, R"({"error":"Stufe nicht gefunden"})"); return; }
                nlohmann::json result = {{"department", department}, {"role", role}, {"added", added}};
                if (added > 0) {
                    audit_record_change(res, nullptr, result);
                    notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
                }
                send_json(res, added > 0 ? 201 : 200, result.dump());
            } catch (std::exception &e) {
                send_internal_error(res, "camps", e);
            }
            return;
        }
        if (!is_uuid(user_id)) { send_json(res, 400, R"({"error":"Person ist ungültig"})"); return; }
        if (!valid_member_role(role)) { send_json(res, 400, R"({"error":"Rolle ist ungültig"})"); return; }
        try {
            if (db.get_camp_member_role(ctx.camp_id, user_id)) {
                send_json(res, 409, R"({"error":"Diese Person ist bereits im Team"})");
                return;
            }
            if (!db.upsert_camp_member(ctx.camp_id, user_id, role.get<std::string>())) {
                send_json(res, 404, R"({"error":"Person nicht gefunden"})");
                return;
            }
            audit_record_change(res, nullptr, {{"user_id", user_id}, {"role", role}});
            notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
            send_json(res, 201, nlohmann::json({{"user_id", user_id}, {"role", role}}).dump());
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

static void patch_camp_member(HttpRes *res, Database &db, WebSocketManager &wm, const CampContext &ctx,
                              const std::string &user_id)
{
    read_json_body(res, [res, &db, &wm, ctx, user_id](const nlohmann::json &body)
                   {
        const nlohmann::json role = body.value("role", nlohmann::json());
        if (!valid_member_role(role)) { send_json(res, 400, R"({"error":"Rolle ist ungültig"})"); return; }
        try {
            auto current = db.get_camp_member_role(ctx.camp_id, user_id);
            if (!current) { send_json(res, 404, R"({"error":"Person nicht im Team"})"); return; }
            if (*current == "manager" && role != "manager" && db.count_camp_managers(ctx.camp_id) <= 1) {
                send_json(res, 409, R"({"error":"Ein Lager braucht mindestens eine Lagerleitung"})");
                return;
            }
            db.upsert_camp_member(ctx.camp_id, user_id, role.get<std::string>());
            audit_record_change(res, {{"user_id", user_id}, {"role", *current}}, {{"user_id", user_id}, {"role", role}});
            notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
            send_json(res, 200, nlohmann::json({{"user_id", user_id}, {"role", role}}).dump());
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

// ---- Day responsibles: PUT /camps/:id/day-responsibles ----------------------

void handle_put_camp_day_responsibles(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string camp_id{req->getParameter(0)};
    std::optional<CampContext> ctx;
    try
    {
        ctx = require_camp(res, req, db, camp_id, "edit");
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
        return;
    }
    if (!ctx)
        return;
    read_json_body(res, [res, &db, &wm, ctx = *ctx](const nlohmann::json &body)
                   {
        const std::string period_id = body.value("period_id", "");
        const auto day = body.value("day_offset", nlohmann::json());
        bool ids_ok = false;
        auto ids = string_ids(body.value("user_ids", nlohmann::json()), ids_ok);
        if (!is_uuid(period_id) || !day.is_number_integer() || day.get<int>() < 0 || day.get<int>() > 100 || !ids_ok) {
            send_json(res, 400, R"({"error":"Ungültige Tagesverantwortliche"})");
            return;
        }
        try {
            auto period = db.camp_get_row("camp_periods", ctx.camp_id, period_id);
            if (period.is_null()) { send_json(res, 404, R"({"error":"Lagerabschnitt nicht gefunden"})"); return; }
            if (day.get<int>() >= camp_period_days(period.value("start_date", ""), period.value("end_date", ""))) {
                send_json(res, 400, R"({"error":"Tag liegt ausserhalb des Lagerabschnitts"})");
                return;
            }
            db.set_camp_day_responsibles(ctx.camp_id, period_id, day.get<int>(), ids);
            audit_record_change(res, nullptr, body);
            notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
            send_json(res, 200, R"({"ok":true})");
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

// ---- POST /camps/:id/:kind --------------------------------------------------

void handle_post_camp_resource(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string camp_id{req->getParameter(0)};
    std::string kind{req->getParameter(1)};
    auto resource = camp_resource(kind);
    if (!resource && kind != "members")
    {
        send_json(res, 404, R"({"error":"Nicht gefunden"})");
        return;
    }
    std::optional<CampContext> ctx;
    try
    {
        const bool manage = kind == "members" || resource->level == CampLevel::Manage;
        ctx = require_camp(res, req, db, camp_id, manage ? "manage" : "edit");
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
        return;
    }
    if (!ctx)
        return;
    if (kind == "members")
    {
        post_camp_member(res, db, wm, *ctx);
        return;
    }
    read_json_body(res, [res, &db, &wm, ctx = *ctx, resource = *resource](const nlohmann::json &body)
                   {
        auto v = validate_camp_fields(resource.kind, body, true);
        if (v.error) { send_json(res, 400, error_json(*v.error).dump()); return; }
        try {
            if (!refs_belong_to_camp(db, ctx.camp_id, v.refs)) {
                send_json(res, 400, R"({"error":"Verweis auf ein unbekanntes Element"})");
                return;
            }
            // A new activity is placed in the program right away (like eCamp).
            nlohmann::json entry;
            std::vector<std::string> responsible_ids;
            if (resource.kind == "activities") {
                entry = {{"period_id", body.value("period_id", "")},
                         {"start_offset", body.value("start_offset", -1LL)},
                         {"end_offset", body.value("end_offset", -1LL)}};
                if (!is_uuid(entry["period_id"].get<std::string>()) || entry["start_offset"].get<long long>() < 0) {
                    send_json(res, 400, R"({"error":"Zeitpunkt im Programm ist erforderlich"})");
                    return;
                }
                if (auto err = check_entry_in_period(db, ctx.camp_id, entry)) {
                    send_json(res, 400, error_json(*err).dump());
                    return;
                }
                bool ok = true;
                if (body.contains("responsible_ids")) responsible_ids = string_ids(body["responsible_ids"], ok);
                if (!ok) { send_json(res, 400, R"({"error":"Verantwortliche sind ungültig"})"); return; }
            }
            if (resource.kind == "schedule-entries") {
                if (auto err = check_entry_in_period(db, ctx.camp_id, v.fields)) {
                    send_json(res, 400, error_json(*err).dump());
                    return;
                }
            }
            auto row = db.camp_insert(resource.table, ctx.camp_id, v.fields);
            if (resource.kind == "activities") {
                entry["activity_id"] = row["id"];
                row["schedule_entry"] = db.camp_insert("camp_schedule_entries", ctx.camp_id, entry);
                if (!responsible_ids.empty())
                    db.set_camp_activity_responsibles(ctx.camp_id, row["id"].get<std::string>(), responsible_ids);
            }
            audit_record_change(res, nullptr, row);
            notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
            send_json(res, 201, row.dump());
        } catch (const CampConstraintError &) {
            send_json(res, 400, R"({"error":"Ungültige Angaben"})");
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

// ---- PATCH /camps/:id/:kind/:rid --------------------------------------------

void handle_patch_camp_resource(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string camp_id{req->getParameter(0)};
    std::string kind{req->getParameter(1)};
    std::string rid{req->getParameter(2)};
    auto resource = camp_resource(kind);
    if ((!resource && kind != "members") || !is_uuid(rid))
    {
        send_json(res, 404, R"({"error":"Nicht gefunden"})");
        return;
    }
    std::optional<CampContext> ctx;
    try
    {
        const bool manage = kind == "members" || resource->level == CampLevel::Manage;
        ctx = require_camp(res, req, db, camp_id, manage ? "manage" : "edit");
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
        return;
    }
    if (!ctx)
        return;
    if (kind == "members")
    {
        patch_camp_member(res, db, wm, *ctx, rid);
        return;
    }
    read_json_body(res, [res, &db, &wm, ctx = *ctx, resource = *resource, rid](const nlohmann::json &body)
                   {
        auto v = validate_camp_fields(resource.kind, body, false);
        if (v.error) { send_json(res, 400, error_json(*v.error).dump()); return; }
        std::optional<std::vector<std::string>> responsible_ids;
        if (resource.kind == "activities" && body.contains("responsible_ids")) {
            bool ok = true;
            responsible_ids = string_ids(body["responsible_ids"], ok);
            if (!ok) { send_json(res, 400, R"({"error":"Verantwortliche sind ungültig"})"); return; }
        }
        try {
            auto before = db.camp_get_row(resource.table, ctx.camp_id, rid);
            if (before.is_null()) { send_json(res, 404, R"({"error":"Nicht gefunden"})"); return; }
            if (!refs_belong_to_camp(db, ctx.camp_id, v.refs)) {
                send_json(res, 400, R"({"error":"Verweis auf ein unbekanntes Element"})");
                return;
            }
            if (resource.kind == "schedule-entries") {
                nlohmann::json merged = before;
                for (auto it = v.fields.begin(); it != v.fields.end(); ++it) merged[it.key()] = it.value();
                if (auto err = check_entry_in_period(db, ctx.camp_id, merged)) {
                    send_json(res, 400, error_json(*err).dump());
                    return;
                }
            }
            if (resource.kind == "periods") {
                const std::string start = v.fields.value("start_date", before.value("start_date", ""));
                const std::string end = v.fields.value("end_date", before.value("end_date", ""));
                const int days = camp_period_days(start, end);
                if (days < 1 || days > 100) {
                    send_json(res, 400, R"json({"error":"Das Enddatum darf nicht vor dem Startdatum liegen (max. 100 Tage)"})json");
                    return;
                }
            }
            auto after = db.camp_update(resource.table, ctx.camp_id, rid, v.fields);
            if (responsible_ids) {
                db.set_camp_activity_responsibles(ctx.camp_id, rid, *responsible_ids);
                after["responsible_ids"] = *responsible_ids;
            }
            audit_record_change(res, before, after);
            notify_camp_changed(db, wm, ctx.camp_id, ctx.user.id);
            send_json(res, 200, after.dump());
        } catch (const CampConstraintError &) {
            send_json(res, 400, R"({"error":"Ungültige Angaben"})");
        } catch (std::exception &e) {
            send_internal_error(res, "camps", e);
        } });
}

// ---- DELETE /camps/:id/:kind/:rid -------------------------------------------

void handle_delete_camp_resource(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    std::string camp_id{req->getParameter(0)};
    std::string kind{req->getParameter(1)};
    std::string rid{req->getParameter(2)};
    auto resource = camp_resource(kind);
    if ((!resource && kind != "members") || !is_uuid(rid))
    {
        send_json(res, 404, R"({"error":"Nicht gefunden"})");
        return;
    }
    try
    {
        if (kind == "members")
        {
            // Managers remove anyone; every member may leave the camp.
            auto self = require_user(res, req, db);
            if (!self)
                return;
            const bool leaving = self->id == rid;
            auto ctx = require_camp(res, req, db, camp_id, leaving ? "read" : "manage");
            if (!ctx)
                return;
            auto current = db.get_camp_member_role(camp_id, rid);
            if (!current)
            {
                send_json(res, 404, R"({"error":"Person nicht im Team"})");
                return;
            }
            if (*current == "manager" && db.count_camp_managers(camp_id) <= 1)
            {
                send_json(res, 409, R"({"error":"Ein Lager braucht mindestens eine Lagerleitung"})");
                return;
            }
            db.delete_camp_member(camp_id, rid);
            audit_record_change(res, {{"user_id", rid}, {"role", *current}}, nullptr);
            notify_camp_changed(db, wm, camp_id, ctx->user.id);
            send_json(res, 204, "");
            return;
        }
        auto ctx = require_camp(res, req, db, camp_id, resource->level == CampLevel::Manage ? "manage" : "edit");
        if (!ctx)
            return;
        auto before = db.camp_get_row(resource->table, camp_id, rid);
        if (before.is_null())
        {
            send_json(res, 404, R"({"error":"Nicht gefunden"})");
            return;
        }
        db.camp_delete(resource->table, camp_id, rid);
        audit_record_change(res, before, nullptr);
        notify_camp_changed(db, wm, camp_id, ctx->user.id);
        send_json(res, 204, "");
    }
    catch (const CampConstraintError &)
    {
        send_json(res, 409, R"({"error":"Wird noch verwendet und kann nicht gelöscht werden"})");
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "camps", e);
    }
}
