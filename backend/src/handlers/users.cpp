#include "handlers/handler_deps.hpp"
#include "infra/audit.hpp"
#include "handlers/handlers.hpp"

static nlohmann::json user_to_json(const UserRecord &u)
{
    nlohmann::json j;
    j["id"] = u.id;
    j["microsoft_oid"] = u.microsoft_oid;
    j["email"] = u.email;
    j["display_name"] = u.display_name;
    j["department"] = u.department ? nlohmann::json(*u.department) : nlohmann::json(nullptr);
    j["role"] = u.role;
    j["time_display_mode"] = u.time_display_mode;
    j["proofreading_enabled"] = u.proofreading_enabled;
    j["notify_material_assigned"] = u.notify_material_assigned;
    j["notify_activity_assigned"] = u.notify_activity_assigned;
    j["notify_activity_reminder"] = u.notify_activity_reminder;
    j["activity_reminder_hours"] = u.activity_reminder_hours;
    j["notify_program_assigned"] = u.notify_program_assigned;
    j["notify_mail_own_activity"] = u.notify_mail_own_activity;
    j["notify_mail_department"] = u.notify_mail_department;
    j["notify_channel_websocket"] = u.notify_channel_websocket;
    j["notify_channel_email"] = u.notify_channel_email;
    j["avatar_color"] = u.avatar_color;
    j["onboarding_pending"] = u.onboarding_pending;
    j["created_at"] = u.created_at;
    j["updated_at"] = u.updated_at;
    return j;
}

// ---- POST /auth/me ----------------------------------------------------------
// Called by the frontend immediately after Microsoft login.
// Validates the token and upserts the user record.

void handle_post_auth_me(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;
    try
    {
        if (claims.oid.rfind("debug:", 0) == 0)
        {
            auto existing = resolve_user(db, claims);
            if (!existing)
            {
                send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
                return;
            }
            // Block non-admins in maintenance mode (debug path).
            if (!is_admin(*existing))
            {
                auto maint = get_maintenance_state(db);
                if (maint.active)
                {
                    nlohmann::json j = {
                        {"error", "maintenance"},
                        {"message", maint.message.empty() ? "Die App befindet sich im Wartungsmodus." : maint.message},
                        {"scheduled_end", maint.scheduled_end},
                    };
                    send_json(res, 503, j.dump());
                    return;
                }
            }
            send_json(res, 200, user_to_json(*existing).dump());
            return;
        }

        // Determine initial role / department for new users.
        std::string initial_role = "Mitglied";
        std::string initial_dept = "Allgemein";
        bool force_role = false;

        // Lowercase email once for all comparisons.
        std::string email_lower = claims.email;
        std::transform(email_lower.begin(), email_lower.end(), email_lower.begin(), ::tolower);

        // ── Debug-Mode ──────────────────────────────────────────────────────
        // If DEBUG_ADMIN_EMAIL matches, force admin role (compile-time gated).
#if DPW_ENABLE_DEBUG_AUTH
        {
            const char *dbg_mail = std::getenv("DEBUG_ADMIN_EMAIL");
            if (dbg_mail && !std::string(dbg_mail).empty())
            {
                std::string dbg_mail_lower(dbg_mail);
                std::transform(dbg_mail_lower.begin(), dbg_mail_lower.end(),
                               dbg_mail_lower.begin(), ::tolower);
                if (email_lower == dbg_mail_lower)
                {
                    initial_role = "admin";
                    initial_dept = "Allgemein";
                    force_role = true;
                }
            }
        }
#endif

        // ── Normale Rollen-Zuweisung (nur wenn kein Debug-Override) ─────────
        if (!force_role)
        {
            // Email contains "admin" → always admin role (applied even for existing users).
            if (email_lower.find("admin") != std::string::npos)
            {
                initial_role = "admin";
                initial_dept = "Allgemein";
                force_role = true;
            }
        }

        // Extract scout name: "Marc Reichardt v/o Breeze" → "Breeze"
        std::string effective_name = claims.display_name;
        {
            std::string lower = claims.display_name;
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
            auto pos = lower.find("v/o");
            if (pos != std::string::npos)
            {
                std::string after = claims.display_name.substr(pos + 3);
                size_t start = after.find_first_not_of(" \t");
                if (start != std::string::npos)
                    effective_name = after.substr(start);
            }
        }

        auto user = db.upsert_user(claims.oid, claims.email, effective_name,
                                   initial_role, initial_dept, force_role);
        if (!user)
        {
            send_json(res, 500, R"({"error":"Datenbankfehler"})");
            return;
        }

        audit_attribute(res, claims, true);

        // Block non-admins when maintenance mode is active.
        if (!is_admin(*user))
        {
            auto maint = get_maintenance_state(db);
            if (maint.active)
            {
                nlohmann::json j = {
                    {"error", "maintenance"},
                    {"message", maint.message.empty() ? "Die App befindet sich im Wartungsmodus." : maint.message},
                    {"scheduled_end", maint.scheduled_end},
                };
                send_json(res, 503, j.dump());
                return;
            }
        }

        send_json(res, 200, user_to_json(*user).dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- GET /me ----------------------------------------------------------------

void handle_get_me(HttpRes *res, HttpReq *req, Database &db)
{
    TokenClaims claims;
    if (!require_auth(res, req, claims))
        return;
    try
    {
        auto user = resolve_user(db, claims);
        if (!user)
        {
            send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
            return;
        }
        send_json(res, 200, user_to_json(*user).dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- GET /users -------------------------------------------------------------

void handle_get_users(HttpRes *res, HttpReq *req, Database &db)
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

        auto users = db.list_users();
        nlohmann::json arr = nlohmann::json::array();
        for (auto &u : users)
            arr.push_back(user_to_json(u));
        send_json(res, 200, arr.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- Debug-only endpoints ---------------------------------------------------

static bool is_debug_mode()
{
#if DPW_ENABLE_DEBUG_AUTH
    return true;
#else
    return false;
#endif
}

// GET /debug/users — list debug-login candidates without auth (debug mode only)
void handle_debug_get_users(HttpRes *res, HttpReq * /*req*/, Database &db)
{
    if (!is_debug_mode())
    {
        send_json(res, 404, R"({"error":"Nicht gefunden"})");
        return;
    }
    try
    {
        auto users = db.list_users();
        nlohmann::json arr = nlohmann::json::array();
        for (auto &u : users)
            arr.push_back({
                {"id", u.id},
                {"display_name", u.display_name},
                {"department", u.department ? nlohmann::json(*u.department) : nlohmann::json(nullptr)},
                {"role", u.role},
            });
        send_json(res, 200, arr.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "handler", e);
    }
}

// ---- PATCH /admin/users/:id -------------------------------------------------

void handle_patch_admin_user(HttpRes *res, HttpReq *req, Database &db)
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

    // Check user management permissions
    auto current_user = resolve_user(db, claims);
    if (!current_user)
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto current_perm = db.get_role_permission(current_user->role);
    if (!is_admin(*current_user) && (!current_perm || (current_perm->user_dept_scope == "none" && current_perm->user_role_scope == "none")))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    std::string target_id{req->getParameter(0)};
    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, target_id, current_user, current_perm, &db](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        std::string display_name = j.value("display_name", "");
        if (display_name.empty()) {
            send_json(res, 400, R"({"error":"display_name is required"})");
            return;
        }

        std::optional<UserRecord> target;
        std::vector<RoleRecord> roles;
        try {
            target = db.get_user_by_id(target_id);
            roles = db.list_roles();
        } catch (const std::exception& e) {
            send_internal_error(res, "handler", e);
            return;
        }
        if (!target) {
            send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
            return;
        }

        // Missing fields keep their current value instead of falling back to a default.
        std::string role = target->role;
        if (j.contains("role") && j["role"].is_string())
            role = j["role"].get<std::string>();
        std::optional<std::string> department = target->department;
        if (j.contains("department")) {
            if (j["department"].is_string())
                department = j["department"].get<std::string>();
            else if (j["department"].is_null())
                department = std::nullopt;
        }

        if (!is_admin(*current_user)) {
            const std::string dept_scope = current_perm ? current_perm->user_dept_scope : "none";
            const std::string role_scope = current_perm ? current_perm->user_role_scope : "none";
            const bool is_self = target_id == current_user->id;

            // Never manage admins, peers or higher-ranked roles.
            if (!can_manage_user_target(*current_user, *target, roles)) {
                send_json(res, 403, R"({"error":"Keine Berechtigung für diesen Benutzer"})");
                return;
            }

            // own scope: only own user record
            if ((dept_scope == "own" || role_scope == "own") && !is_self) {
                send_json(res, 403, R"({"error":"Keine Berechtigung"})");
                return;
            }

            // own_dept scope: only users in same department
            if (dept_scope == "own_dept" || role_scope == "own_dept") {
                if (!current_user->department || !target->department ||
                    *target->department != *current_user->department) {
                    send_json(res, 403, R"({"error":"Keine Berechtigung"})");
                    return;
                }
            }

            if (role != target->role) {
                if (role_scope == "none") {
                    send_json(res, 403, R"({"error":"Keine Berechtigung, Rollen zu ändern"})");
                    return;
                }
                if (is_self) {
                    send_json(res, 403, R"({"error":"Die eigene Rolle kann nicht geändert werden"})");
                    return;
                }
                const int current_rank = role_rank(roles, current_user->role);
                const int new_rank = role_rank(roles, role);
                if (current_rank < 0 || new_rank < 0 || new_rank <= current_rank) {
                    send_json(res, 403, R"({"error":"Diese Rolle darf nicht vergeben werden"})");
                    return;
                }
            }

            if (department != target->department) {
                // Same rule as PATCH /me: own department only changes with scope own/all.
                const bool may_change =
                    dept_scope == "all" || (dept_scope == "own" && is_self) ||
                    (dept_scope == "own_dept" && !is_self && department && current_user->department &&
                     *department == *current_user->department);
                if (!may_change) {
                    send_json(res, 403, R"({"error":"Keine Berechtigung, die Stufe zu ändern"})");
                    return;
                }
            }
        }

        try {
            auto user = db.update_user_admin(target_id, display_name, department, role);
            if (!user) {
                send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
                return;
            }
            audit_record_change(res, target ? user_to_json(*target) : nlohmann::json(nullptr), user_to_json(*user));
            cache_bump_version(db, "activities");
            cache_bump_version(db, "activity");
            cache_bump_version(db, "mail_templates");
            send_json(res, 200, user_to_json(*user).dump());
        } catch (std::exception& e) {
            send_internal_error(res, "handler", e);
        } });
}

// ---- DELETE /admin/users/:id ------------------------------------------------

void handle_delete_admin_user(HttpRes *res, HttpReq *req, Database &db)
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
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }
    auto current_perm = db.get_role_permission(current_user->role);
    if (!is_admin(*current_user) && (!current_perm || (current_perm->user_dept_scope == "none" && current_perm->user_role_scope == "none")))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    std::string target_id{req->getParameter(0)};

    // Cannot delete yourself
    if (target_id == current_user->id)
    {
        send_json(res, 400, R"({"error":"Du kannst dich nicht selbst löschen"})");
        return;
    }

    auto target = db.get_user_by_id(target_id);
    if (!target)
    {
        send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
        return;
    }

    if (!can_manage_user_target(*current_user, *target, db.list_roles()))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung für diesen Benutzer"})");
        return;
    }

    // own scope: only own user record (self-delete still blocked above)
    if (!is_admin(*current_user) && (current_perm->user_dept_scope == "own" || current_perm->user_role_scope == "own"))
    {
        send_json(res, 403, R"({"error":"Keine Berechtigung"})");
        return;
    }

    // own_dept scope: only users in same department
    if (!is_admin(*current_user) && (current_perm->user_dept_scope == "own_dept" || current_perm->user_role_scope == "own_dept"))
    {
        if (!current_user->department || !target->department ||
            *target->department != *current_user->department)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }
    }

    if (db.delete_user(target_id))
    {
        audit_record_change(res, user_to_json(*target), nullptr);
        cache_bump_version(db, "activities");
        cache_bump_version(db, "activity");
        cache_bump_version(db, "mail_templates");
        send_json(res, 200, R"({"ok":true})");
    }
    else
    {
        send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
    }
}

// ---- PATCH /me --------------------------------------------------------------

void handle_patch_me(HttpRes *res, HttpReq *req, Database &db)
{
    // Read auth synchronously before onData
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

    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, claims, &db](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (j.is_discarded()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        // Fetch current user once; own profile updates require an existing user record.
        auto current_user = resolve_user(db, claims);
        if (!current_user) {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return;
        }

        // display_name is managed by login (Azure AD / v/o extraction), not user-editable
        std::string display_name = current_user->display_name;

        // Keep the current department unless an explicit department key is provided.
        std::optional<std::string> department = current_user->department;
        if (j.contains("department")) {
            std::optional<std::string> requested_department = current_user->department;
            if (j["department"].is_string()) {
                requested_department = j["department"].get<std::string>();
            } else if (j["department"].is_null()) {
                // NULL means explicit department removal.
                requested_department = std::nullopt;
            }

            // Only enforce permission when the department actually changes.
            if (requested_department != current_user->department) {
                auto perm = db.get_role_permission(current_user->role);
                if (!perm || (perm->user_dept_scope != "all" && perm->user_dept_scope != "own")) {
                    send_json(res, 403, R"({"error":"Stufe kann nicht selbst geändert werden"})");
                    return;
                }
            }
            department = requested_department;
        }

        std::optional<std::string> time_display_mode;
        if (j.contains("time_display_mode") && j["time_display_mode"].is_string()) {
            std::string mode = j["time_display_mode"].get<std::string>();
            if (mode != "minutes" && mode != "clock") {
                send_json(res, 400, R"({"error":"Ungültiger time_display_mode"})");
                return;
            }
            time_display_mode = mode;
        }

        std::optional<bool> proofreading_enabled;
        if (j.contains("proofreading_enabled")) {
            if (!j["proofreading_enabled"].is_boolean()) {
                send_json(res, 400, R"({"error":"proofreading_enabled muss ein Boolean sein"})");
                return;
            }
            proofreading_enabled = j["proofreading_enabled"].get<bool>();
        }

        std::optional<bool> notify_material_assigned;
        if (j.contains("notify_material_assigned") && j["notify_material_assigned"].is_boolean()) {
            notify_material_assigned = j["notify_material_assigned"].get<bool>();
        }

        std::optional<bool> notify_activity_assigned;
        if (j.contains("notify_activity_assigned") && j["notify_activity_assigned"].is_boolean()) {
            notify_activity_assigned = j["notify_activity_assigned"].get<bool>();
        }

        std::optional<bool> notify_program_assigned;
        std::optional<bool> notify_activity_reminder;
        std::optional<int> activity_reminder_hours;
        if (j.contains("activity_reminder_hours")) {
            const auto &hours = j["activity_reminder_hours"];
            if (!hours.is_number_integer() || (hours != 2 && hours != 24 && hours != 48)) {
                send_json(res, 400, R"({"error":"activity_reminder_hours muss 2, 24 oder 48 sein"})");
                return;
            }
            activity_reminder_hours = hours.get<int>();
        }
        if (j.contains("notify_activity_reminder")) {
            if (!j["notify_activity_reminder"].is_boolean()) {
                send_json(res, 400, R"({"error":"notify_activity_reminder muss ein Boolean sein"})");
                return;
            }
            notify_activity_reminder = j["notify_activity_reminder"].get<bool>();
        }

        if (j.contains("notify_program_assigned") && j["notify_program_assigned"].is_boolean()) {
            notify_program_assigned = j["notify_program_assigned"].get<bool>();
        }

        std::optional<bool> notify_mail_own_activity;
        if (j.contains("notify_mail_own_activity") && j["notify_mail_own_activity"].is_boolean()) {
            notify_mail_own_activity = j["notify_mail_own_activity"].get<bool>();
        }

        std::optional<bool> notify_mail_department;
        if (j.contains("notify_mail_department") && j["notify_mail_department"].is_boolean()) {
            notify_mail_department = j["notify_mail_department"].get<bool>();
        }

        std::optional<bool> notify_channel_websocket;
        if (j.contains("notify_channel_websocket") && j["notify_channel_websocket"].is_boolean()) {
            notify_channel_websocket = j["notify_channel_websocket"].get<bool>();
        }

        std::optional<bool> notify_channel_email;
        if (j.contains("notify_channel_email") && j["notify_channel_email"].is_boolean()) {
            notify_channel_email = j["notify_channel_email"].get<bool>();
        }

        std::optional<bool> onboarding_pending;
        if (j.contains("onboarding_pending")) {
            if (!j["onboarding_pending"].is_boolean()) {
                send_json(res, 400, R"({"error":"onboarding_pending muss ein Boolean sein"})");
                return;
            }
            onboarding_pending = j["onboarding_pending"].get<bool>();
        }

        std::optional<std::string> avatar_color;
        if (j.contains("avatar_color") && j["avatar_color"].is_string()) {
            std::string color = j["avatar_color"].get<std::string>();
            if (color.size() == 7 && color[0] == '#') {
                avatar_color = color;
            }
        }

        try {
            auto user = db.update_user(
                current_user->microsoft_oid,
                display_name,
                department,
                time_display_mode,
                notify_material_assigned,
                notify_activity_assigned,
                notify_program_assigned,
                notify_mail_own_activity,
                notify_mail_department,
                notify_channel_websocket,
                notify_channel_email,
                avatar_color,
                notify_activity_reminder,
                activity_reminder_hours,
                proofreading_enabled,
                onboarding_pending
            );
            if (!user) {
                send_json(res, 404, R"({"error":"Benutzer nicht gefunden"})");
                return;
            }
            audit_record_change(res, user_to_json(*current_user), user_to_json(*user));
            send_json(res, 200, user_to_json(*user).dump());
        } catch (std::exception& e) {
            send_internal_error(res, "handler", e);
        } });
}

// ---- POST /admin/onboarding/assign ------------------------------------------
// Marks the guided onboarding tour as pending again, for all users or a selection.
// Body: {"all": true} or {"user_ids": ["<uuid>", ...]}.

void handle_post_admin_onboarding_assign(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm)
{
    try
    {
        if (!require_admin(res, req, db))
            return;
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "onboarding assign", e);
        return;
    }

    auto buf = std::make_shared<std::string>();
    res->onAborted([] {});
    res->onData([res, buf, &db, &wm](std::string_view chunk, bool last)
                {
        buf->append(chunk.data(), chunk.size());
        if (!last) return;

        auto j = nlohmann::json::parse(*buf, nullptr, false);
        if (!j.is_object()) {
            send_json(res, 400, R"({"error":"Ungültiges JSON-Format"})");
            return;
        }

        bool all_users = false;
        if (j.contains("all")) {
            if (!j["all"].is_boolean()) {
                send_json(res, 400, R"({"error":"all muss ein Boolean sein"})");
                return;
            }
            all_users = j["all"].get<bool>();
        }

        std::vector<std::string> user_ids;
        if (!all_users) {
            if (!j.contains("user_ids") || !j["user_ids"].is_array() || j["user_ids"].empty()) {
                send_json(res, 400, R"({"error":"Bitte mindestens einen Benutzer auswählen"})");
                return;
            }
            if (j["user_ids"].size() > 5000) {
                send_json(res, 400, R"({"error":"Zu viele Benutzer ausgewählt"})");
                return;
            }
            for (const auto &id : j["user_ids"]) {
                if (!id.is_string() || id.get<std::string>().empty() || id.get<std::string>().size() > 64) {
                    send_json(res, 400, R"({"error":"Ungültige Benutzer-ID"})");
                    return;
                }
                user_ids.push_back(id.get<std::string>());
            }
        }

        try {
            auto assigned = db.assign_onboarding(user_ids, all_users);
            if (!all_users && assigned.empty()) {
                send_json(res, 404, R"({"error":"Keine passenden Benutzer gefunden"})");
                return;
            }
            audit_record_change(res, nullptr, {{"onboarding_pending", true}});
            if (!assigned.empty())
                wm.send_to_user_ids(assigned, nlohmann::json{{"event", "onboarding_assigned"}}.dump());
            send_json(res, 200, nlohmann::json{{"assigned", assigned.size()}}.dump());
        } catch (std::exception& e) {
            send_internal_error(res, "onboarding assign", e);
        } });
}
