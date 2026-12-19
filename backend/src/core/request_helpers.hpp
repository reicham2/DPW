#pragma once
#include <string>
#include <optional>
#include <vector>
#include "core/http.hpp"
#include "infra/auth.hpp"
#include "core/models/user.hpp"
#include "core/models/admin.hpp"
#include "json.hpp"

class Database;

bool require_auth(HttpRes *res, HttpReq *req, TokenClaims &out_claims);
std::string auth_token_from_header(HttpRes *res, const std::string &auth_header);

TokenClaims validate_token(const std::string &token);
std::optional<UserRecord> resolve_user(Database &db, const TokenClaims &claims);
// Logs the exception and answers 500 with a generic message; never send e.what() to clients.
void send_internal_error(HttpRes *res, const char *context, const std::exception &e);
// Logs why a token was rejected and answers 401 "Nicht autorisiert" without the detail.
void send_unauthorized(HttpRes *res, const std::exception &e);

struct ActivityAccess
{
    UserRecord user;
    RolePermission permission;
    std::vector<RoleDeptAccess> dept_access;
};

// Answers 403 and returns false when the admin switched off the feature that
// owns `route` (see utils/features.hpp), or released it only for system
// administrators and the caller is none. Routes without a feature always pass.
bool require_route_feature(HttpRes *res, HttpReq *req, Database &db, const std::string &route);

// System administrator: role `admin` or user management for all roles.
bool is_system_admin(Database &db, const UserRecord &user);

std::optional<ActivityAccess> require_activity_access(HttpRes *res, Database &db, const TokenClaims &claims);

struct MaintenanceState
{
    bool enabled{false};
    bool scheduled_now{false};
    bool active{false};
    std::string message;
    std::string scheduled_start;
    std::string scheduled_end;
    nlohmann::json windows = nlohmann::json::array();
    nlohmann::json upcoming_windows = nlohmann::json::array();
};

MaintenanceState get_maintenance_state(Database &db);
void sync_azure_runtime_env_from_db(Database &db);
