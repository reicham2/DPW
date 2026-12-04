#include "core/request_helpers.hpp"
#include "core/http.hpp"
#include "infra/auth.hpp"
#include "infra/audit.hpp"
#include "db/database.hpp"
#include "json.hpp"
#include "utils/strings.hpp"
#include <string>
#include <stdexcept>
#include <cstdio>
#include <utility>

#if !defined(DPW_ENABLE_DEBUG_AUTH)
#define DPW_ENABLE_DEBUG_AUTH 0
#endif

TokenClaims validate_token(const std::string &token)
{
#if DPW_ENABLE_DEBUG_AUTH
    if (token.rfind("debug:", 0) == 0)
    {
        std::string user_id = token.substr(6);
        if (user_id.empty())
            throw std::runtime_error("debug token: user_id missing");
        TokenClaims c;
        c.oid = "debug:" + user_id;
        c.email = "debug@local";
        c.display_name = "Debug";
        c.tid = "debug";
        return c;
    }
#endif

    return validate_microsoft_token(token);
}

bool require_auth(HttpRes *res, HttpReq *req, TokenClaims &out_claims)
{
    std::string auth_header{req->getHeader("authorization")};
    std::string token = extract_bearer_token(auth_header);
    if (token.empty())
    {
        send_json(res, 401, R"({"error":"Nicht autorisiert"})");
        return false;
    }
    try
    {
        out_claims = validate_token(token);
    }
    catch (std::exception &e)
    {
        send_unauthorized(res, e);
        return false;
    }
    try
    {
        audit_attribute(res, out_claims);
        return true;
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "audit attribution; operation blocked", e);
        return false;
    }
}

std::string auth_token_from_header(HttpRes *res, const std::string &auth_header)
{
    std::string token = extract_bearer_token(auth_header);
    if (token.empty())
    {
        send_json(res, 401, R"({"error":"Nicht autorisiert"})");
    }
    return token;
}

std::optional<UserRecord> resolve_user(Database &db, const TokenClaims &claims)
{
    if (claims.oid.rfind("debug:", 0) == 0)
        return db.get_user_by_id(claims.oid.substr(6));
    return db.get_user_by_oid(claims.oid);
}

std::optional<ActivityAccess> require_activity_access(HttpRes *res, Database &db, const TokenClaims &claims)
{
    try
    {
        auto user = resolve_user(db, claims);
        if (!user)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return std::nullopt;
        }

        auto permission = db.get_role_permission(user->role);
        if (!permission)
        {
            send_json(res, 403, R"({"error":"Keine Berechtigung"})");
            return std::nullopt;
        }

        auto dept_access = db.list_role_dept_access(user->role);
        return ActivityAccess{std::move(*user), std::move(*permission), std::move(dept_access)};
    }
    catch (const std::exception &e)
    {
        send_internal_error(res, "activity access", e);
        return std::nullopt;
    }
}

void send_unauthorized(HttpRes *res, const std::exception &e)
{
    fprintf(stderr, "[auth] token rejected: %s\n", sanitize_for_log(e.what()).c_str());
    send_json(res, 401, R"({"error":"Nicht autorisiert"})");
}

void send_internal_error(HttpRes *res, const char *context, const std::exception &e)
{
    fprintf(stderr, "[error] %s: %s\n", context, sanitize_for_log(e.what()).c_str());
    if (std::string(e.what()) == "Öffentliche Basis-URL ist nicht konfiguriert")
    {
        send_json(res, 409, R"({"error":"Öffentliche Basis-URL ist nicht konfiguriert"})");
        return;
    }
    send_json(res, 500, R"({"error":"Interner Serverfehler"})");
}
