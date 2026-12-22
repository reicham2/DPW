#pragma once
#include <vector>
#include <optional>
#include <string>
#include <utility>
#include <map>
#include <libpq-fe.h>
#include "core/models/all_models.hpp"
#include "core/models/user.hpp"
#include "core/models/notification.hpp"
#include "core/models/mail.hpp"
#include "core/models/admin.hpp"
#include "core/models/share.hpp"
#include <stdexcept>

// Thrown by the camp row helpers when PostgreSQL rejects values (check, foreign key, not null).
struct CampConstraintError : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

class Database
{
public:
    explicit Database(const std::string &conn_str, bool sync_schema = true);
    ~Database();

    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    std::string begin_audit_event(const std::string &action, const std::string &resource_type,
                                 const std::string &resource_id);
    void attribute_audit_event(const std::string &id, const std::string &actor_id,
                               const std::string &actor_name);
    void set_audit_resource(const std::string &id, const std::string &resource_type,
                            const std::string &resource_id);
    void finish_audit_event(const std::string &id, const std::string &outcome, int status,
                           const std::string &created_id, const nlohmann::json &details = nlohmann::json::object());
    int purge_audit_events_older_than_days(int days);
    nlohmann::json list_audit_events(int limit, const std::string &before,
                                    const std::string &actor, const std::string &outcome);

    // Activities
    std::vector<Activity> list_activities();
    std::optional<Activity> get_activity_by_id(const std::string &id);
    std::optional<Activity> create_activity(const ActivityInput &input);
    std::optional<std::pair<Activity, Activity>> update_activity(
        const std::string &id, const ActivityInput &input,
        const std::optional<std::string> &expected_updated_at = std::nullopt,
        bool preserve_non_guest_fields = false, bool *conflict = nullptr);
    std::optional<ActivityEvaluation> get_activity_evaluation(const std::string &activity_id);
    bool save_activity_actuals(const std::string &activity_id, const std::optional<int> &actual_participants,
                               const std::optional<std::string> &actual_start_time,
                               const std::optional<std::string> &actual_end_time);
    bool save_activity_feedback(const std::string &activity_id, const std::string &author_id,
                                const std::string &author_name, const std::optional<int> &rating,
                                const std::string &positive, const std::string &improvements,
                                const std::string &action_items, const std::string &notes);
    bool delete_activity(const std::string &id);
    bool soft_delete_activity(const std::string &id, const std::string &deleted_by_user_id);
    bool restore_activity(const std::string &id);
    bool permanently_delete_activity(const std::string &id);
    int purge_deleted_activities_older_than_days(int days);
    void purge_expired_activity_notifications();
    std::vector<DeletedActivityRecord> list_deleted_activities();
    std::optional<int> get_activity_midata_children_value(const std::string &activity_id);
    bool set_activity_midata_children_value(const std::string &activity_id, int value);
    std::optional<nlohmann::json> get_activity_weather_snapshot(const std::string &activity_id);
    bool set_activity_weather_snapshot(const std::string &activity_id, const nlohmann::json &snapshot);
    std::optional<std::string> get_activity_weather_location(const std::string &activity_id);
    bool set_activity_weather_location(const std::string &activity_id, const std::string &location);

    // Predefined locations
    std::vector<std::string> get_predefined_locations();
    std::vector<LocationRecord> list_predefined_locations();
    std::optional<LocationRecord> get_predefined_location_by_id(const std::string &id);
    std::optional<LocationRecord> create_predefined_location(const std::string &name);
    std::optional<LocationRecord> update_predefined_location(const std::string &id, const std::string &name);
    bool delete_predefined_location(const std::string &id);

    std::vector<std::string> get_predefined_materials();
    std::vector<MaterialNameRecord> list_predefined_materials();
    std::optional<MaterialNameRecord> get_predefined_material_by_id(const std::string &id);
    std::optional<MaterialNameRecord> create_predefined_material(const std::string &name);
    std::optional<MaterialNameRecord> update_predefined_material(const std::string &id, const std::string &name);
    bool delete_predefined_material(const std::string &id);

    // Attachments
    std::optional<Attachment> add_attachment(const std::string &activity_id,
                                             const std::string &filename,
                                             const std::string &content_type,
                                             const std::string &data_base64);
    std::vector<Attachment> list_attachments(const std::string &activity_id);
    std::optional<AttachmentData> get_attachment_data(const std::string &id);
    bool delete_attachment(const std::string &id);
    std::optional<Attachment> add_program_image(const std::string &activity_id,
                                                const std::string &filename,
                                                const std::string &content_type,
                                                const std::string &data_base64);
    std::optional<ProgramImageData> get_program_image_data(const std::string &id, bool include_data = true);
    bool delete_program_image(const std::string &id);

    // Users
    std::vector<UserRecord> list_users();
    // initial_role / initial_dept only used when inserting a new user.
    // force_role=true also updates role on conflict (used for admin-email detection).
    std::optional<UserRecord> upsert_user(const std::string &oid,
                                          const std::string &email,
                                          const std::string &display_name,
                                          const std::string &initial_role = "Mitglied",
                                          const std::string &initial_dept = "Allgemein",
                                          bool force_role = false);
    std::optional<UserRecord> get_user_by_oid(const std::string &oid);
    std::optional<UserRecord> get_user_by_id(const std::string &id);
    std::string add_proofreading_word(const std::string &user_id, const std::string &word);
    bool delete_proofreading_word(const std::string &user_id, const std::string &word);
    std::vector<int> known_proofreading_words(const std::string &user_id, const nlohmann::json &words);
    std::vector<UserRecord> get_users_by_ids(const std::vector<std::string> &ids);
    // Update own profile (display_name only; department blocked by role on handler level).
    std::optional<UserRecord> update_user(const std::string &oid,
                                          const std::string &display_name,
                                          const std::optional<std::string> &department,
                                          const std::optional<std::string> &time_display_mode = std::nullopt,
                                          const std::optional<bool> &notify_material_assigned = std::nullopt,
                                          const std::optional<bool> &notify_activity_assigned = std::nullopt,
                                          const std::optional<bool> &notify_program_assigned = std::nullopt,
                                          const std::optional<bool> &notify_mail_own_activity = std::nullopt,
                                          const std::optional<bool> &notify_mail_department = std::nullopt,
                                          const std::optional<bool> &notify_channel_websocket = std::nullopt,
                                          const std::optional<bool> &notify_channel_email = std::nullopt,
                                          const std::optional<std::string> &avatar_color = std::nullopt,
                                          const std::optional<bool> &notify_activity_reminder = std::nullopt,
                                          const std::optional<int> &activity_reminder_hours = std::nullopt,
                                          const std::optional<bool> &proofreading_enabled = std::nullopt,
                                          const std::optional<bool> &onboarding_pending = std::nullopt);
    // Admin: mark the onboarding tour as pending for all users (empty ids) or the given ids.
    // Returns the ids of the users that were updated.
    std::vector<std::string> assign_onboarding(const std::vector<std::string> &user_ids, bool all_users);
    void create_due_activity_reminders();
    std::vector<NotificationRecord> claim_activity_reminder_deliveries();
    std::optional<NotificationRecord> get_current_activity_reminder(const std::string &notification_id);
    void finish_activity_reminder_delivery(const std::string &notification_id, bool delivered);

    // Admin: update any user's display_name, department and role.
    std::optional<UserRecord> update_user_admin(const std::string &id,
                                                const std::string &display_name,
                                                const std::optional<std::string> &department,
                                                const std::string &role);
    // Admin: delete a user by id.
    bool delete_user(const std::string &id);

    // Mail templates
    std::vector<MailTemplate> list_mail_templates();
    std::vector<MailTemplate> list_mail_templates(const std::string &department);
    std::optional<MailTemplate> get_mail_template_by_department(const std::string &department);
    std::optional<MailTemplate> get_mail_template_by_id(const std::string &id);
    std::optional<MailTemplate> create_mail_template(const std::string &name,
                                                     const std::string &department,
                                                     const std::string &subject,
                                                     const std::string &body,
                                                     const std::vector<std::string> &recipients,
                                                     const std::vector<std::string> &cc,
                                                     bool is_default = false);
    std::optional<MailTemplate> update_mail_template(const std::string &id,
                                                     const std::string &name,
                                                     const std::string &subject,
                                                     const std::string &body,
                                                     const std::vector<std::string> &recipients,
                                                     const std::vector<std::string> &cc,
                                                     bool is_default = false);
    bool delete_mail_template(const std::string &id);
    std::optional<MailTemplate> upsert_mail_template(const std::string &department,
                                                     const std::string &subject,
                                                     const std::string &body,
                                                     const std::vector<std::string> &recipients,
                                                     const std::vector<std::string> &cc);

    // Event templates
    std::vector<EventTemplate> list_event_templates();
    std::vector<EventTemplate> list_event_templates(const std::string &department);
    std::optional<EventTemplate> get_event_template_by_department(const std::string &department);
    std::optional<EventTemplate> get_event_template_by_id(const std::string &id);
    std::optional<EventTemplate> create_event_template(const std::string &name,
                                                      const std::string &department,
                                                      const std::string &title,
                                                      const std::string &body,
                                                      bool is_default = false);
    std::optional<EventTemplate> update_event_template(const std::string &id,
                                                      const std::optional<std::string> &name,
                                                      const std::optional<std::string> &title,
                                                      const std::optional<std::string> &body,
                                                      const std::optional<bool> &is_default);
    bool delete_event_template(const std::string &id);
    std::optional<EventTemplate> upsert_event_template(const std::string &department,
                                                       const std::string &title,
                                                       const std::string &body);

    // Event publications
    std::optional<EventPublication> get_event_publication(const std::string &activity_id);
    std::optional<EventPublication> upsert_event_publication(const std::string &activity_id,
                                                             const std::string &published_by,
                                                             const std::string &title,
                                                             const std::string &body_html);
    // Returns false when no publication of the activity exists (anymore).
    bool update_event_publication_wp_id(const std::string &activity_id, const std::string &wp_event_id);
    bool delete_event_publication(const std::string &activity_id);

    // Send mail via Microsoft Graph
    bool send_mail(const std::string &access_token,
                   const std::string &from_email,
                   const std::vector<std::string> &to_emails,
                   const std::vector<std::string> &cc_emails,
                   const std::string &subject,
                   const std::string &body_html);

    // Sent mails log
    std::optional<SentMail> log_sent_mail(const std::string &activity_id,
                                          const std::string &sender_id,
                                          const std::string &sender_email,
                                          const std::vector<std::string> &to_emails,
                                          const std::vector<std::string> &cc_emails,
                                          const std::string &subject,
                                          const std::string &body_html);
    std::vector<SentMail> list_sent_mails(const std::string &activity_id);

    // Notifications
    std::optional<NotificationRecord> create_notification(const std::string &user_id,
                                                          const std::string &category,
                                                          const std::string &title,
                                                          const std::string &message,
                                                          const std::optional<std::string> &link,
                                                          const nlohmann::json &payload = nlohmann::json::object());
    std::vector<NotificationRecord> list_notifications_for_user(const std::string &user_id, int limit = 50);
    bool mark_notification_read(const std::string &user_id, const std::string &notification_id);
    bool mark_all_notifications_read(const std::string &user_id);

    // Web push subscriptions
    std::optional<PushSubscriptionRecord> upsert_push_subscription(const std::string &user_id,
                                                                   const std::string &endpoint,
                                                                   const std::string &p256dh,
                                                                   const std::string &auth);
    bool delete_push_subscription(const std::string &user_id, const std::string &endpoint);
    bool delete_push_subscription_by_endpoint(const std::string &endpoint);
    std::vector<PushSubscriptionRecord> list_push_subscriptions_for_user(const std::string &user_id);
    std::optional<NotificationRecord> get_latest_unread_notification_for_push(const std::string &endpoint,
                                                                              const std::string &auth);

    // Mail drafts
    std::optional<MailDraft> get_mail_draft(const std::string &activity_id);
    std::optional<MailDraft> upsert_mail_draft(const std::string &activity_id,
                                               const std::vector<std::string> &recipients,
                                               const std::vector<std::string> &cc,
                                               const std::string &subject,
                                               const std::string &body_html,
                                               const std::string &updated_by);
    bool delete_mail_draft(const std::string &activity_id);
    // Form drafts
    std::optional<FormDraft> get_form_draft(const std::string &activity_id);
    std::optional<FormDraft> upsert_form_draft(const std::string &activity_id,
                                               const std::string &form_type,
                                               const std::string &title,
                                               const std::string &questions_json,
                                               const std::string &updated_by);
    bool delete_form_draft(const std::string &activity_id);

    // Departments CRUD
    std::vector<DepartmentRecord> list_departments();
    std::optional<DepartmentRecord> create_department(const std::string &name,
                                                      const std::string &color,
                                                      const std::optional<std::string> &midata_group_id = std::nullopt,
                                                      const std::vector<std::string> &midata_child_roles = {});
    std::optional<DepartmentRecord> update_department(const std::string &name, const std::string &new_name,
                                                      const std::string &color,
                                                      const std::optional<std::string> &midata_group_id = std::nullopt,
                                                      const std::vector<std::string> &midata_child_roles = {});
    bool delete_department(const std::string &name);
    bool delete_department_with_transfers(const std::string &name,
                                          const std::string &transfer_activities_to,
                                          bool delete_activities,
                                          const std::string &transfer_users_to,
                                          bool delete_users);

    // Roles CRUD
    std::vector<RoleRecord> list_roles();
    std::optional<RoleRecord> create_role(const std::string &name, const std::string &color);
    std::optional<RoleRecord> update_role(const std::string &name, const std::string &new_name,
                                          const std::string &color);
    bool move_role(const std::string &name, bool move_up);
    bool reorder_roles(const std::vector<std::string> &ordered_names);
    bool delete_role(const std::string &name,
                     const std::string &transfer_users_to = "",
                     bool delete_users = false);

    // Role permissions
    std::vector<RolePermission> list_role_permissions();
    std::optional<RolePermission> get_role_permission(const std::string &role);
    bool update_role_permission(const std::string &role,
                                bool can_read_own_dept,
                                bool can_write_own_dept,
                                bool can_read_all_depts,
                                bool can_write_all_depts,
                                const std::string &activity_read_scope,
                                const std::string &activity_create_scope,
                                const std::string &activity_edit_scope,
                                const std::string &mail_send_scope,
                                const std::string &mail_templates_scope,
                                const std::string &form_scope,
                                const std::string &form_templates_scope,
                                const std::string &event_templates_scope,
                                const std::string &event_publish_scope,
                                const std::string &user_dept_scope,
                                const std::string &user_role_scope,
                                const std::string &locations_manage_scope,
                                const std::string &materials_manage_scope,
                                const std::string &ideenkiste_scope,
                                const std::string &ideenkiste_add_scope,
                                const std::string &ideenkiste_delete_scope);

    // Role department access
    std::vector<RoleDeptAccess> list_role_dept_access(const std::string &role);
    std::vector<RoleDeptAccess> list_all_role_dept_access();
    bool set_role_dept_access(const std::string &role, const std::string &department,
                              bool can_read, bool can_write);

    // ── Forms ────────────────────────────────────────────────────────────────

    // Form CRUD (one form per activity)
    std::optional<SignupForm> get_form_for_activity(const std::string &activity_id);
    std::optional<SignupForm> create_form(const std::string &activity_id,
                                          const std::string &form_type,
                                          const std::string &title,
                                          const std::string &created_by,
                                          const std::vector<FormQuestion> &questions);
    std::optional<SignupForm> update_form(const std::string &activity_id,
                                          const std::string &form_type,
                                          const std::string &title,
                                          const std::vector<FormQuestion> &questions);
    bool delete_form(const std::string &activity_id);

    // Public form access (no auth)
    std::optional<SignupForm> get_form_by_id(const std::string &form_id);
    std::optional<SignupForm> get_form_for_public_slug(const std::string &public_slug);

    // Responses
    std::optional<FormResponse> submit_response(const std::string &form_id,
                                                const std::string &submission_mode,
                                                const std::string &user_agent,
                                                const std::string &ip_address,
                                                const std::vector<std::pair<std::string, std::string>> &answers);
    std::vector<FormResponse> list_responses(const std::string &form_id);
    std::optional<FormResponse> get_response(const std::string &response_id);
    bool delete_response(const std::string &response_id);

    // Stats
    nlohmann::json get_form_stats(const std::string &form_id);

    // Templates
    std::vector<FormTemplate> list_form_templates(const std::string &department);
    std::optional<FormTemplate> create_form_template(const std::string &name,
                                                     const std::string &department,
                                                     const std::string &form_type,
                                                     const nlohmann::json &template_config,
                                                     const std::string &created_by,
                                                     bool is_default = false);
    std::optional<FormTemplate> update_form_template(const std::string &id,
                                                     const std::string &name,
                                                     const std::string &form_type,
                                                     const nlohmann::json &template_config,
                                                     bool is_default = false);
    bool delete_form_template(const std::string &id);

    // Ideenkiste CRUD
    std::vector<IdeenkisteItem> list_ideenkiste(const std::string &dept_filter = "");
    std::optional<IdeenkisteItem> get_ideenkiste_item(const std::string &id);
    std::optional<IdeenkisteItem> create_ideenkiste_item(const IdeenkisteInput &input);
    std::optional<IdeenkisteItem> update_ideenkiste_item(const std::string &id, const IdeenkisteInput &input);
    bool delete_ideenkiste_item(const std::string &id);

    // Activity share links
    std::optional<ActivityShareLink> create_share_link(const std::string &activity_id,
                                                       const std::string &created_by);
    std::optional<ActivityShareLink> get_share_link(const std::string &activity_id);
    bool delete_share_link(const std::string &activity_id);
    std::optional<Activity> get_activity_by_share_token(const std::string &token);
    std::optional<ActivityGuestEditLink> create_guest_edit_link(const std::string &activity_id,
                                                                 const std::string &created_by,
                                                                 const std::string &token_hash,
                                                                 int expires_in_days);
    std::optional<ActivityGuestEditLink> get_guest_edit_link(const std::string &activity_id);
    std::optional<ActivityGuestEditLink> get_guest_edit_link_by_token_hash(const std::string &token_hash);
    bool delete_guest_edit_link(const std::string &activity_id);

    // Activity import from the annual Excel date list
    ActivityImportConfig get_activity_import_config();
    void replace_activity_import_config(const ActivityImportConfig &config);
    // For each item: true when a non-deleted activity with the same department, date and title exists.
    std::vector<bool> find_activity_import_duplicates(const std::vector<ActivityImportItem> &items);
    struct ActivityImportCreateResult
    {
        std::string batch_id;
        std::vector<Activity> created;
        int skipped{0};
    };
    // With publish_events, an Event publication is stored for every created activity,
    // rendered from the Stufe's default Event template (keyed by department).
    ActivityImportCreateResult create_activity_import(const std::string &file_name,
                                                      const std::string &user_id,
                                                      const std::string &user_name,
                                                      const std::vector<ActivityImportItem> &items,
                                                      bool publish_events = false,
                                                      const std::map<std::string, EventTemplate> &default_event_templates = {});
    std::map<std::string, EventTemplate> default_event_templates();
    std::vector<ActivityImportPendingEvent> list_activity_import_pending_events(const std::string &batch_id);
    std::vector<std::string> list_activity_import_pending_deletions(const std::string &batch_id);
    void remove_activity_import_pending_deletion(const std::string &batch_id, const std::string &wp_event_id);
    void add_activity_import_pending_deletion(const std::string &batch_id, const std::string &wp_event_id);
    void mark_activity_import_website_sync(const std::string &batch_id, bool finished);
    bool activity_import_batch_exists(const std::string &batch_id);
    std::vector<ActivityImportBatch> list_activity_import_batches(int limit, int undo_days);
    enum class ActivityImportUndoStatus
    {
        Undone,
        NotFound,
        AlreadyUndone,
        Expired,
    };
    struct ActivityImportUndoResult
    {
        ActivityImportUndoStatus status{ActivityImportUndoStatus::NotFound};
        std::vector<Activity> deleted;
    };
    ActivityImportUndoResult undo_activity_import(const std::string &batch_id,
                                                  const std::string &user_name,
                                                  int undo_days);

    // Camp planning (db_camps.cpp). JSON is assembled in SQL; handlers/camps.cpp
    // whitelists tables/columns and validates values before calling these.
    struct CampAccessRow
    {
        bool exists{false};
        std::optional<std::string> member_role;
        std::optional<std::string> department;
    };
    nlohmann::json list_camps_for_user(const std::string &user_id,
                                       const std::optional<std::string> &department, bool admin);
    CampAccessRow get_camp_access(const std::string &camp_id, const std::string &user_id);
    nlohmann::json get_camp_full(const std::string &camp_id);
    // Creates the camp with its first period, default categories, states and
    // material lists, and makes the creator its manager. Returns the camp id.
    std::string create_camp(const std::string &title, const std::string &short_title,
                            const std::string &motto, const std::optional<std::string> &department,
                            const std::string &creator_id, const std::string &period_description,
                            const std::string &start_date, const std::string &end_date);
    bool delete_camp(const std::string &camp_id);
    // Generic row helpers for whitelisted camp tables. They return null JSON when
    // the row does not exist and throw CampConstraintError on invalid values.
    nlohmann::json camp_insert(const std::string &table, const std::string &camp_id,
                               const nlohmann::json &fields);
    nlohmann::json camp_update(const std::string &table, const std::string &camp_id,
                               const std::string &id, const nlohmann::json &fields);
    nlohmann::json camp_get_row(const std::string &table, const std::string &camp_id, const std::string &id);
    bool camp_delete(const std::string &table, const std::string &camp_id, const std::string &id);
    // Replaces responsibles; ids that are not camp members are ignored.
    void set_camp_activity_responsibles(const std::string &camp_id, const std::string &activity_id,
                                        const std::vector<std::string> &user_ids);
    void set_camp_day_responsibles(const std::string &camp_id, const std::string &period_id, int day_offset,
                                   const std::vector<std::string> &user_ids);
    bool upsert_camp_member(const std::string &camp_id, const std::string &user_id, const std::string &role);
    // Adds every user of a department who is not in the team yet; returns how many
    // were added, or -1 when the department does not exist.
    // Lagerdraht images (bytes stay out of get_camp_full).
    std::optional<nlohmann::json> add_camp_post_image(const std::string &camp_id, const std::string &post_id,
                                                      const std::string &filename, const std::string &content_type,
                                                      const std::string &data_base64);
    int count_camp_post_images(const std::string &camp_id, const std::string &post_id);
    // True if another Lagerdraht (kind 'draht') exists for that day.
    bool camp_draht_exists(const std::string &camp_id, const std::string &period_id, long long day_offset,
                           const std::string &except_id);
    std::optional<ProgramImageData> get_camp_post_image(const std::string &camp_id, const std::string &image_id);
    // Post an image belongs to, or nullopt.
    std::optional<std::string> camp_post_image_post_id(const std::string &camp_id, const std::string &image_id);
    // Website publication: image list with their WordPress copies, and status updates.
    struct CampWpImage
    {
        std::string id, filename, content_type, wp_media_id, wp_media_url;
    };
    std::vector<CampWpImage> camp_post_images_for_wp(const std::string &post_id);
    void set_camp_post_image_wp(const std::string &image_id, const std::string &media_id, const std::string &url);
    // status '' / 'pending' / 'published' / 'failed'; wp_post_id and link are kept when empty.
    void set_camp_post_wp(const std::string &post_id, const std::string &status, const std::string &error,
                          const std::string &wp_post_id = "", const std::string &link = "");
    void clear_camp_post_wp(const std::string &post_id);
    // Schedules the post for an ISO time; false if the time is not at least a minute ahead.
    bool schedule_camp_post_wp(const std::string &post_id, const std::string &iso_time);
    // Turns a pending schedule into "now" (publish immediately); past dates stay.
    void unschedule_camp_post_wp(const std::string &post_id);
    struct CampWpDate
    {
        std::string date_gmt; // YYYY-MM-DDTHH:MM:SS (UTC)
        bool future = false;
    };
    std::optional<CampWpDate> camp_post_wp_date(const std::string &post_id);
    std::optional<nlohmann::json> delete_camp_post_image(const std::string &camp_id, const std::string &image_id);
    int add_camp_department_members(const std::string &camp_id, const std::string &department, const std::string &role);
    bool delete_camp_member(const std::string &camp_id, const std::string &user_id);
    std::optional<std::string> get_camp_member_role(const std::string &camp_id, const std::string &user_id);
    int count_camp_managers(const std::string &camp_id);
    // Users who can open the camp (members, its department, admins) for live updates.
    std::vector<std::string> camp_audience_user_ids(const std::string &camp_id);

    // App settings (supports encrypted secret values)
    bool set_app_setting(const std::string &key,
                         bool is_secret,
                         const std::string &value,
                         const std::string &encryption_key = "");
    bool clear_app_setting(const std::string &key, bool is_secret);
    bool has_app_setting(const std::string &key, bool is_secret);
    std::optional<std::string> get_app_setting(const std::string &key,
                                               bool is_secret,
                                               const std::string &encryption_key = "");

private:
    PGconn *conn_{nullptr};
    void ensure_connected();
    void run_schema_sync();

    Activity row_to_activity(PGresult *res, int row);
    Program row_to_program(PGresult *res, int row);
    Attachment row_to_attachment(PGresult *res, int row);
    UserRecord row_to_user(PGresult *res, int row);
    MailTemplate row_to_mail_template(PGresult *res, int row);
    EventTemplate row_to_event_template(PGresult *res, int row);
    EventPublication row_to_event_publication(PGresult *res, int row);
    SentMail row_to_sent_mail(PGresult *res, int row);
    NotificationRecord row_to_notification(PGresult *res, int row);
    PushSubscriptionRecord row_to_push_subscription(PGresult *res, int row);
    MailDraft row_to_mail_draft(PGresult *res, int row);
    FormDraft row_to_form_draft(PGresult *res, int row);
    DepartmentRecord row_to_department(PGresult *res, int row);
    RoleRecord row_to_role(PGresult *res, int row);
    RolePermission row_to_role_perm(PGresult *res, int row);
    RoleDeptAccess row_to_role_dept_access(PGresult *res, int row);
    LocationRecord row_to_location(PGresult *res, int row);
    MaterialNameRecord row_to_material_name(PGresult *res, int row);
    void attach_programs(std::vector<Activity> &activities);
    void attach_programs_single(Activity &a);
    std::string copy_program_image_references(const std::string &description,
                                              const std::optional<std::string> &activity_id,
                                              const std::optional<std::string> &ideenkiste_id,
                                              std::map<std::string, std::string> &copies);

    static std::vector<std::string> parse_pg_array(const char *raw);
    static std::string format_material_param(const std::vector<std::string> &material);
    static std::string format_material_items_param(const std::vector<MaterialItem> &items);

    IdeenkisteItem row_to_ideenkiste(PGresult *res, int row);
    FormQuestion row_to_form_question(PGresult *res, int row);
    SignupForm row_to_signup_form(PGresult *res, int row);
    FormResponse row_to_form_response(PGresult *res, int row);
    FormTemplate row_to_form_template(PGresult *res, int row);
    void attach_questions(std::vector<SignupForm> &forms);
    void attach_questions_single(SignupForm &f);
};
