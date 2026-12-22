#include "utils/permissions.hpp"
#include "utils/strings.hpp"

// ── Permission helpers ──────────────────────────────────────────────────────

bool is_admin(const UserRecord &user) { return user.role == "admin"; }

bool has_dept_access(const std::vector<RoleDeptAccess> &dept_access,
                     const std::string &dept, bool write)
{
    for (const auto &da : dept_access)
    {
        if (da.department == dept && (write ? da.can_write : da.can_read))
            return true;
    }
    return false;
}

bool can_create_dept(const RolePermission &perm, const UserRecord &user,
                     const std::vector<RoleDeptAccess> &dept_access,
                     const std::string &dept)
{
    if (is_admin(user))
        return true;
    if (perm.activity_create_scope == "all")
        return true;
    if (perm.activity_create_scope == "own_dept" && user.department && *user.department == dept)
        return true;
    return has_dept_access(dept_access, dept, true);
}

bool can_create_activity(const RolePermission &perm, const UserRecord &user,
                         const std::vector<RoleDeptAccess> &dept_access,
                         const std::optional<std::string> &department)
{
    if (!department || department->empty())
        return is_admin(user) || perm.activity_create_scope == "all";
    return can_create_dept(perm, user, dept_access, *department);
}

bool can_read_dept(const RolePermission &perm, const UserRecord &user,
                   const std::vector<RoleDeptAccess> &dept_access,
                   const std::string &dept)
{
    if (is_admin(user))
        return true;
    if (perm.activity_read_scope == "all")
        return true;
    if (perm.activity_read_scope == "same_dept" && user.department && *user.department == dept)
        return true;
    return has_dept_access(dept_access, dept, false);
}

bool can_manage_department_scope(const UserRecord &user, const std::string &scope,
                                 const std::string &department)
{
    return is_admin(user) || scope == "all" ||
           (scope == "own_dept" && user.department && *user.department == department);
}

bool is_activity_responsible(const Activity &activity, const UserRecord &user,
                             const std::string &email)
{
    for (const auto &responsible : activity.responsible)
    {
        const std::string trimmed = trim_ascii(responsible);
        if (trimmed.empty())
            continue;
        if (trimmed == user.id)
            return true;
    }

    auto normalize = [](const std::string &value)
    {
        return to_lower_ascii(trim_ascii(value));
    };

    const std::string user_name = normalize(user.display_name);
    const std::string user_email = normalize(email);
    std::string user_email_local;
    auto at = user_email.find('@');
    if (at != std::string::npos)
        user_email_local = user_email.substr(0, at);

    for (const auto &responsible : activity.responsible)
    {
        const std::string candidate = normalize(responsible);
        if (candidate.empty())
            continue;
        if (candidate == user_name || candidate == user_email || (!user_email_local.empty() && candidate == user_email_local))
            return true;
    }
    return false;
}

bool is_activity_responsible_by_id(const Activity &activity, const UserRecord &user)
{
    for (const auto &responsible : activity.responsible)
        if (trim_ascii(responsible) == user.id)
            return true;
    return false;
}

bool can_read_activity(const RolePermission &perm, const UserRecord &user,
                       const std::vector<RoleDeptAccess> &dept_access,
                       const Activity &activity)
{
    if (is_admin(user))
        return true;
    // Users assigned as responsible must see the activities they can edit,
    // even when it belongs to another department.
    if (is_activity_responsible_by_id(activity, user))
        return true;
    if (perm.activity_read_scope == "all")
        return true;
    if (!activity.department)
        return perm.activity_read_scope != "none";
    const std::string &dept = *activity.department;
    if (perm.activity_read_scope == "same_dept" && user.department && *user.department == dept)
        return true;
    return has_dept_access(dept_access, dept, false);
}

bool can_edit_activity(const RolePermission &perm, const UserRecord &user,
                       const Activity &activity, const std::string &email)
{
    if (is_admin(user))
        return true;
    if (perm.activity_edit_scope == "all")
        return true;
    if (perm.activity_edit_scope == "same_dept")
        return (activity.department && user.department && *activity.department == *user.department) ||
               is_activity_responsible(activity, user, email);
    if (perm.activity_edit_scope == "own")
        return is_activity_responsible(activity, user, email);
    return false;
}

bool can_publish_event(const RolePermission &perm, const UserRecord &user,
                       const Activity &activity, const std::string &email)
{
    if (is_admin(user))
        return true;
    if (perm.event_publish_scope == "all")
        return true;
    if (perm.event_publish_scope == "own_dept")
        return (activity.department && user.department && *activity.department == *user.department) ||
               is_activity_responsible(activity, user, email);
    if (perm.event_publish_scope == "own")
        return is_activity_responsible(activity, user, email);
    return false;
}

int role_rank(const std::vector<RoleRecord> &roles, const std::string &role)
{
    for (size_t i = 0; i < roles.size(); ++i)
        if (roles[i].name == role)
            return static_cast<int>(i);
    return -1;
}

bool can_manage_user_target(const UserRecord &actor, const UserRecord &target,
                            const std::vector<RoleRecord> &roles)
{
    if (is_admin(actor))
        return true;
    if (actor.id == target.id)
        return true;
    if (is_admin(target))
        return false;
    const int actor_rank = role_rank(roles, actor.role);
    const int target_rank = role_rank(roles, target.role);
    // Roles are ordered from most to least privileged; only strictly lower roles can be managed.
    return actor_rank >= 0 && target_rank > actor_rank;
}

bool can_manage_activity_form(const RolePermission &perm, const UserRecord &user,
                              const Activity &activity, const std::string &email)
{
    if (is_admin(user))
        return true;
    if (perm.form_scope == "all")
        return true;
    if (perm.form_scope == "same_dept" && activity.department && user.department &&
        *activity.department == *user.department)
        return true;
    if (perm.form_scope == "own" && is_activity_responsible(activity, user, email))
        return true;
    return false;
}

std::string camp_effective_role(const UserRecord &user,
                                const std::optional<std::string> &member_role,
                                const std::optional<std::string> &camp_department)
{
    if (is_admin(user))
        return "manager";
    if (member_role && (*member_role == "manager" || *member_role == "member" || *member_role == "guest"))
        return *member_role;
    if (camp_department && !camp_department->empty() && user.department && *user.department == *camp_department)
        return "guest";
    return "";
}

bool camp_role_can_read(const std::string &role) { return !role.empty(); }
bool camp_role_can_edit(const std::string &role) { return role == "manager" || role == "member"; }
bool camp_role_can_manage(const std::string &role) { return role == "manager"; }
