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
bool can_create_activity_in_departments(const RolePermission &perm, const UserRecord &user,
                                        const std::vector<RoleDeptAccess> &dept_access,
                                        const std::vector<std::string> &departments);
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
bool can_link_activity_department(const RolePermission &perm, const UserRecord &user,
                                  const std::vector<RoleDeptAccess> &dept_access,
                                  const Activity &activity, const std::string &email,
                                  const std::string &department);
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
