#pragma once
#include <string>
#include <vector>
#include "core/models/activity.hpp"
#include "core/models/user.hpp"
#include "core/models/admin.hpp"

// ── Permission helpers ──────────────────────────────────────────────────────

bool is_admin(const UserRecord &user);
bool has_dept_access(const std::vector<RoleDeptAccess> &dept_access,
                     const std::string &dept, bool write);
bool can_create_dept(const RolePermission &perm, const UserRecord &user,
                     const std::vector<RoleDeptAccess> &dept_access,
                     const std::string &dept);
bool can_create_activity(const RolePermission &perm, const UserRecord &user,
                         const std::vector<RoleDeptAccess> &dept_access,
                         const std::optional<std::string> &department);
bool can_read_dept(const RolePermission &perm, const UserRecord &user,
                   const std::vector<RoleDeptAccess> &dept_access,
                   const std::string &dept);
bool can_manage_department_scope(const UserRecord &user, const std::string &scope,
                                 const std::string &department);
bool is_activity_responsible(const Activity &activity, const UserRecord &user,
                             const std::string &email);
bool is_activity_responsible_by_id(const Activity &activity, const UserRecord &user);
bool can_read_activity(const RolePermission &perm, const UserRecord &user,
                       const std::vector<RoleDeptAccess> &dept_access,
                       const Activity &activity);
bool can_edit_activity(const RolePermission &perm, const UserRecord &user,
                       const Activity &activity, const std::string &email);
bool can_publish_event(const RolePermission &perm, const UserRecord &user,
                       const Activity &activity, const std::string &email);
// Position of a role in the ordered role list (0 = most privileged), -1 if unknown.
int role_rank(const std::vector<RoleRecord> &roles, const std::string &role);
// Whether actor may edit/delete target in user management (never peers, higher roles or admins).
bool can_manage_user_target(const UserRecord &actor, const UserRecord &target,
                            const std::vector<RoleRecord> &roles);
// form_scope check for an activity's signup form, its responses, stats and drafts.
bool can_manage_activity_form(const RolePermission &perm, const UserRecord &user,
                              const Activity &activity, const std::string &email);

// ── Camp planning ───────────────────────────────────────────────────────────
// Effective camp role: "manager", "member", "guest" or "" (no access).
// Admins manage every camp; users of the camp's department may read it as guests.
std::string camp_effective_role(const UserRecord &user,
                                const std::optional<std::string> &member_role,
                                const std::optional<std::string> &camp_department);
bool camp_role_can_read(const std::string &role);
bool camp_role_can_edit(const std::string &role);   // program, activities, material
bool camp_role_can_manage(const std::string &role); // camp settings, periods, categories, team
