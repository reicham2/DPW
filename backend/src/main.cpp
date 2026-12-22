#include "App.h"
#include "infra/app_config.hpp"
#include "infra/audit.hpp"
#include "db/database.hpp"
#include "infra/ws_manager.hpp"
#include "infra/cron_scheduler.hpp"
#include "infra/activity_reminders.hpp"
#include "infra/activity_import_sync.hpp"
#include "infra/camp_website_sync.hpp"
#include "utils/activity_helpers.hpp"
#include "handlers/handlers.hpp"
#include "utils/strings.hpp"
#include <cstdlib>
#include <string>
#include <cstdio>
#include <vector>
#include <curl/curl.h>

static std::string env(const char *key, const char *def = "")
{
     const char *v = std::getenv(key);
     return v ? v : def;
}

static bool has_valid_encryption_key_env(const char *key)
{
     const char *raw = std::getenv(key);
     if (!raw)
          return false;

     std::string value(raw);
     const auto first = value.find_first_not_of(" \t\r\n");
     if (first == std::string::npos)
          return false;
     const auto last = value.find_last_not_of(" \t\r\n");
     value = value.substr(first, last - first + 1);

     // Guard common placeholder/comment mistakes from .env files.
     if (!value.empty() && value.front() == '#')
          return false;

     return true;
}

int main()
{
     // Disable stdout buffering so logs appear immediately in Docker
     setvbuf(stdout, nullptr, _IONBF, 0);

     curl_global_init(CURL_GLOBAL_DEFAULT);

     if (!has_valid_encryption_key_env("DPW_CONFIG_ENCRYPTION_KEY"))
     {
          std::fprintf(stderr, "[config] DPW_CONFIG_ENCRYPTION_KEY is required and must not be empty/placeholder. Refusing to start.\n");
          return 1;
     }

     std::string conn_str =
         "host=" + env("POSTGRES_HOST", "db") +
         " port=" + env("POSTGRES_PORT", "5432") +
         " dbname=" + env("POSTGRES_DB", "activities") +
         " user=" + env("POSTGRES_USER", "postgres") +
         " password=" + env("POSTGRES_PASSWORD", "");

     Database db(conn_str);
     std::vector<std::string> config_import_warnings;
     int imported_env_settings = app_config::import_env_overrides_to_db(db, config_import_warnings);
     if (imported_env_settings > 0)
          printf("[config] imported %d ENV setting(s) into DB\n", imported_env_settings);
     for (const auto &warn : config_import_warnings)
          fprintf(stderr, "[config] %s\n", warn.c_str());

     std::string vapid_error;
     bool vapid_generated = false;
     if (!app_config::ensure_generated_vapid(db, vapid_error, vapid_generated))
     {
          std::fprintf(stderr, "[config] VAPID setup failed: %s\n", vapid_error.c_str());
          return 1;
     }
     if (vapid_generated)
          std::printf("[config] generated VAPID key pair and stored it encrypted in DB\n");

     auto azure_tenant = db.get_app_setting(app_config::kAzureTenantId, false);
     auto azure_client = db.get_app_setting(app_config::kAzureClientId, false);
     auto azure_secret = app_config::get(db, app_config::kAzureClientSecret);
     if (azure_tenant && !azure_tenant->empty())
          setenv("AZURE_TENANT_ID", azure_tenant->c_str(), 1);
     if (azure_client && !azure_client->empty())
          setenv("AZURE_CLIENT_ID", azure_client->c_str(), 1);
     if (azure_secret && !azure_secret->empty())
          setenv("AZURE_CLIENT_SECRET", azure_secret->c_str(), 1);

     WebSocketManager wm(db);
     auto *http_loop = uWS::Loop::get();
     CronScheduler cron;
     const std::string job_conn_str = conn_str +
         " connect_timeout=5 options='-c statement_timeout=30000 -c lock_timeout=5000'";
     ActivityImportSync import_sync(job_conn_str);
     CampWebsiteSync camp_website_sync(job_conn_str);
     cron.add("audit-retention", "Audit Log aufbewahren / rotieren", 60, [job_conn_str]
     {
          Database job_db(job_conn_str, false);
          const int days = audit_retention_days(app_config::get_or(job_db, app_config::kAuditRetentionDays, "14"));
          const int deleted = job_db.purge_audit_events_older_than_days(days);
          if (deleted > 0)
               std::printf("[cron] audit-retention: deleted %d events older than %d days\n", deleted, days);
     });
     cron.add("expired-notifications", "Abgelaufene Aktivitaetsbenachrichtigungen", 1, [job_conn_str]
     {
          Database job_db(job_conn_str, false);
          job_db.purge_expired_activity_notifications();
     });
     cron.add("activity-trash", "Aktivitaeten-Papierkorb (90 Tage)", 1440, [job_conn_str]
     {
          Database job_db(job_conn_str, false);
          const int deleted = job_db.purge_deleted_activities_older_than_days(90);
          if (deleted > 0)
               std::printf("[cron] activity-trash: deleted %d activities\n", deleted);
     });
     cron.add("activity-reminders", "Erinnerungen an kommende Aktivitaeten", 1, [job_conn_str, http_loop, &db, &wm]
     {
          Database job_db(job_conn_str, false);
          run_activity_reminders(job_db, [http_loop, &db, &wm](const NotificationRecord &note)
          {
               http_loop->defer([id = note.id, &db, &wm]
               {
                    try {
                         auto current = db.get_current_activity_reminder(id);
                         if (current) {
                              nlohmann::json message = {{"event", "notification"}, {"notification", notification_to_json(*current)}};
                              wm.send_to_user_ids({current->user_id}, message.dump());
                         }
                    } catch (const std::exception &e) {
                         std::fprintf(stderr, "[activity-reminders] WebSocket delivery failed: %s\n", e.what());
                    }
               });
          });
     });

     AuditApp(db)
         // CORS preflight
         .options("/*", [](auto *res, auto * /*req*/)
                  { res->writeHeader("Access-Control-Allow-Origin", "*")
                        ->writeHeader("Access-Control-Allow-Methods", "GET,POST,PUT,PATCH,DELETE,OPTIONS")
                        ->writeHeader("Access-Control-Allow-Headers", "Content-Type,Authorization,X-Guest-Edit-Token")
                        ->writeStatus("204 No Content")
                        ->end(); })

         // Health check (no auth required — used by Docker healthcheck)
         .get("/health", [](auto *res, auto * /*req*/)
              { res->writeHeader("Access-Control-Allow-Origin", "*")
                    ->writeStatus("200 OK")
                    ->end("ok"); })

         // Lightweight status endpoint (always 200)
         .get("/status", [](auto *res, auto * /*req*/)
              { res->writeHeader("Access-Control-Allow-Origin", "*")
                    ->writeStatus("200 OK")
                    ->end("ok"); })

         // Initial auth setup (no auth required, only effective while auth config is incomplete)
         .get("/setup/auth-config", [&](auto *res, auto *req)
              { handle_get_setup_auth_config(res, req, db); })
         .post("/setup/auth-config", [&](auto *res, auto *req)
               { handle_post_setup_auth_config(res, req, db); })

         // Maintenance mode (public status + admin management)
         .get("/admin/cron-jobs", [&](auto *res, auto *req)
              { handle_get_admin_cron_jobs(res, req, db, cron); })
         .put("/admin/cron-jobs/:id", [&](auto *res, auto *req)
              { handle_put_admin_cron_job(res, req, db, cron); })
         .get("/maintenance", [&](auto *res, auto *req)
              { handle_get_maintenance(res, req, db); })
         .get("/admin/maintenance", [&](auto *res, auto *req)
              { handle_get_admin_maintenance(res, req, db); })
         .put("/admin/maintenance", [&](auto *res, auto *req)
              { handle_put_admin_maintenance(res, req, db, wm); })

         // Debug-only endpoints (compiled out in Release)
         .get("/debug/users", [&](auto *res, auto *req)
              { handle_debug_get_users(res, req, db); })

         // Auth + user endpoints
         .post("/auth/me", [&](auto *res, auto *req)
               { handle_post_auth_me(res, req, db); })
         .get("/me", [&](auto *res, auto *req)
              { handle_get_me(res, req, db); })
         .get("/users", [&](auto *res, auto *req)
              { handle_get_users(res, req, db); })
         .patch("/me", [&](auto *res, auto *req)
                { handle_patch_me(res, req, db); })
         .get("/my-permissions", [&](auto *res, auto *req)
              { handle_get_my_permissions(res, req, db); })
         .get("/notifications", [&](auto *res, auto *req)
              { handle_get_notifications(res, req, db); })
         .patch("/notifications/:id/read", [&](auto *res, auto *req)
                { handle_patch_notification_read(res, req, db); })
         .post("/notifications/read-all", [&](auto *res, auto *req)
               { handle_post_notifications_read_all(res, req, db); })
         .get("/push/vapid-public-key", [&](auto *res, auto *req)
              { handle_get_push_vapid_public_key(res, req, db); })
         .post("/push/subscriptions", [&](auto *res, auto *req)
               { handle_post_push_subscription(res, req, db); })
         .del("/push/subscriptions", [&](auto *res, auto *req)
              { handle_delete_push_subscription(res, req, db); })
         .post("/push/payload", [&](auto *res, auto *req)
               { handle_post_push_payload(res, req, db); })

         // Admin endpoints
         .get("/admin/audit-log", [&](auto *res, auto *req)
              { handle_get_admin_audit_log(res, req, db); })
         .patch("/admin/users/:id", [&](auto *res, auto *req)
                { handle_patch_admin_user(res, req, db); })
         .del("/admin/users/:id", [&](auto *res, auto *req)
              { handle_delete_admin_user(res, req, db); })
         .post("/admin/onboarding/assign", [&](auto *res, auto *req)
               { handle_post_admin_onboarding_assign(res, req, db, wm); })

         // Permission management (admin only)
         .get("/admin/roles", [&](auto *res, auto *req)
              { handle_get_roles(res, req, db); })
         .post("/admin/roles", [&](auto *res, auto *req)
               { handle_post_role(res, req, db); })
         .post("/admin/roles/reorder", [&](auto *res, auto *req)
               { handle_post_roles_reorder(res, req, db); })
         .post("/admin/roles/:name/move", [&](auto *res, auto *req)
               { handle_post_role_move(res, req, db); })
         .patch("/admin/roles/:name", [&](auto *res, auto *req)
                { handle_patch_role(res, req, db); })
         .del("/admin/roles/:name", [&](auto *res, auto *req)
              { handle_delete_role(res, req, db, wm); })
         .get("/admin/departments", [&](auto *res, auto *req)
              { handle_get_departments(res, req, db); })
         .get("/admin/midata-status", [&](auto *res, auto *req)
              { handle_get_admin_midata_status(res, req, db); })
         .get("/admin/container-logs", [&](auto *res, auto *req)
              { handle_get_admin_container_logs(res, req, db); })
         .get("/admin/app-settings", [&](auto *res, auto *req)
              { handle_get_admin_app_settings(res, req, db); })
         .put("/admin/app-settings/:key", [&](auto *res, auto *req)
              { handle_put_admin_app_setting(res, req, db); })
         .put("/admin/features", [&](auto *res, auto *req)
              { handle_put_admin_features(res, req, db, wm); })
         .post("/admin/reset-azure-auth", [&](auto *res, auto *req)
               { handle_post_admin_reset_azure_auth(res, req, db); })
         .post("/admin/departments", [&](auto *res, auto *req)
               { handle_post_department(res, req, db); })
         .patch("/admin/departments/:name", [&](auto *res, auto *req)
                { handle_patch_department(res, req, db); })
         .del("/admin/departments/:name", [&](auto *res, auto *req)
              { handle_delete_department(res, req, db, wm); })
         .get("/admin/role-permissions", [&](auto *res, auto *req)
              { handle_get_role_permissions(res, req, db); })
         .put("/admin/role-permissions", [&](auto *res, auto *req)
              { handle_put_role_permission(res, req, db); })
         .get("/admin/role-dept-access", [&](auto *res, auto *req)
              { handle_get_role_dept_access(res, req, db); })
         .put("/admin/role-dept-access", [&](auto *res, auto *req)
              { handle_put_role_dept_access(res, req, db); })
         .get("/admin/activities/trash", [&](auto *res, auto *req)
              { handle_get_admin_activity_trash(res, req, db); })
         .post("/admin/activities/:id/restore", [&](auto *res, auto *req)
               { handle_post_admin_activity_restore(res, req, db, wm); })
         .del("/admin/activities/:id/trash", [&](auto *res, auto *req)
              { handle_delete_admin_activity_trash(res, req, db, wm); })
         .get("/admin/activity-import/config", [&](auto *res, auto *req)
              { handle_get_activity_import_config(res, req, db); })
         .put("/admin/activity-import/config", [&](auto *res, auto *req)
              { handle_put_activity_import_config(res, req, db); })
         .post("/admin/activity-import/preview", [&](auto *res, auto *req)
               { handle_post_activity_import_preview(res, req, db); })
         .post("/admin/activity-import", [&](auto *res, auto *req)
               { handle_post_activity_import(res, req, db, wm, import_sync); })
         .get("/admin/activity-import/batches", [&](auto *res, auto *req)
              { handle_get_activity_import_batches(res, req, db); })
         .post("/admin/activity-import/batches/:id/undo", [&](auto *res, auto *req)
               { handle_post_activity_import_undo(res, req, db, wm, import_sync); })
         .post("/admin/activity-import/batches/:id/website-sync", [&](auto *res, auto *req)
               { handle_post_activity_import_website_sync(res, req, db, import_sync); })

         // Static data
         .get("/departments", [&](auto *res, auto *req)
              { handle_get_departments(res, req, db); })

         // Activities list + create
         .get("/activities", [&](auto *res, auto *req)
              { handle_get_activities(res, req, db); })
         .post("/activities", [&](auto *res, auto *req)
               { handle_post_activity(res, req, db, wm); })

         // Camp planning (/camp); specific routes before the generic ones
         .get("/camps", [&](auto *res, auto *req)
              { handle_get_camps(res, req, db); })
         .post("/camps", [&](auto *res, auto *req)
               { handle_post_camp(res, req, db); })
         .put("/camps/:id/day-responsibles", [&](auto *res, auto *req)
              { handle_put_camp_day_responsibles(res, req, db, wm); })
         .post("/camps/:id/posts/:pid/images", [&](auto *res, auto *req)
               { handle_post_camp_post_image(res, req, db, wm); })
         .put("/camps/:id/posts/:pid/website", [&](auto *res, auto *req)
              { handle_put_camp_post_website(res, req, db, wm, camp_website_sync); })
         .del("/camps/:id/posts/:pid/website", [&](auto *res, auto *req)
              { handle_delete_camp_post_website(res, req, db, wm); })
         .get("/camps/:id/post-images/:iid", [&](auto *res, auto *req)
              { handle_get_camp_post_image(res, req, db); })
         .post("/camps/:id/:kind", [&](auto *res, auto *req)
               { handle_post_camp_resource(res, req, db, wm); })
         .patch("/camps/:id/:kind/:rid", [&](auto *res, auto *req)
                { handle_patch_camp_resource(res, req, db, wm); })
         .del("/camps/:id/:kind/:rid", [&](auto *res, auto *req)
              { handle_delete_camp_resource(res, req, db, wm); })
         .get("/camps/:id", [&](auto *res, auto *req)
              { handle_get_camp(res, req, db); })
         .patch("/camps/:id", [&](auto *res, auto *req)
                { handle_patch_camp(res, req, db, wm); })
         .del("/camps/:id", [&](auto *res, auto *req)
              { handle_delete_camp(res, req, db, wm); })

         // Predefined locations
         .get("/locations", [&](auto *res, auto *req)
              { handle_get_locations(res, req, db); })
         .get("/admin/locations", [&](auto *res, auto *req)
              { handle_get_locations_admin(res, req, db); })
         .post("/admin/locations", [&](auto *res, auto *req)
               { handle_post_location(res, req, db); })
         .patch("/admin/locations/:id", [&](auto *res, auto *req)
                { handle_patch_location(res, req, db); })
         .del("/admin/locations/:id", [&](auto *res, auto *req)
              { handle_delete_location(res, req, db); })

         // Predefined materials
         .get("/materials/predefined", [&](auto *res, auto *req)
              { handle_get_materials_predefined(res, req, db); })
         .post("/proofreading/check", [&](auto *res, auto *req)
               { handle_post_proofreading_check(res, req, db); })
         .post("/proofreading/dictionary", [&](auto *res, auto *req)
               { handle_proofreading_dictionary(res, req, db, false); })
         .del("/proofreading/dictionary", [&](auto *res, auto *req)
              { handle_proofreading_dictionary(res, req, db, true); })
         .get("/admin/materials", [&](auto *res, auto *req)
              { handle_get_materials_admin(res, req, db); })
         .post("/admin/materials", [&](auto *res, auto *req)
               { handle_post_material(res, req, db); })
         .patch("/admin/materials/:id", [&](auto *res, auto *req)
                { handle_patch_material(res, req, db); })
         .del("/admin/materials/:id", [&](auto *res, auto *req)
              { handle_delete_material(res, req, db); })

         // Attachments — must be registered BEFORE /activities/:id
         .get("/activities/:id/attachments", [&](auto *res, auto *req)
              { handle_get_attachments(res, req, db); })
         .post("/activities/:id/attachments", [&](auto *res, auto *req)
               { handle_post_attachment(res, req, db); })
         .post("/activities/:id/program-images", [&](auto *res, auto *req)
               { handle_post_attachment(res, req, db, true); })
         .get("/program-images/:id", [&](auto *res, auto *req)
              { handle_get_program_image(res, req, db); })
         .del("/program-images/:id", [&](auto *res, auto *req)
              { handle_delete_program_image(res, req, db); })
         .get("/attachments/:id/download", [&](auto *res, auto *req)
              { handle_get_attachment_download(res, req, db); })
         .del("/attachments/:id", [&](auto *res, auto *req)
              { handle_delete_attachment(res, req, db); })

         // Activity share links — must be registered BEFORE /activities/:id
         .post("/activities/:id/share", [&](auto *res, auto *req)
               { handle_post_share_link(res, req, db); })
         .get("/activities/:id/share", [&](auto *res, auto *req)
              { handle_get_share_link(res, req, db); })
         .del("/activities/:id/share", [&](auto *res, auto *req)
              { handle_delete_share_link(res, req, db); })
         .post("/activities/:id/guest-edit-link", [&](auto *res, auto *req)
               { handle_post_guest_edit_link(res, req, db); })
         .get("/activities/:id/guest-edit-link", [&](auto *res, auto *req)
              { handle_get_guest_edit_link(res, req, db); })
         .del("/activities/:id/guest-edit-link", [&](auto *res, auto *req)
              { handle_delete_guest_edit_link(res, req, db); })
         // Public shared activity view (no auth)
         .get("/shared/:token/program-images/:id", [&](auto *res, auto *req)
              { handle_get_shared_program_image(res, req, db); })
         .get("/shared/:token", [&](auto *res, auto *req)
              { handle_get_shared_activity(res, req, db); })
         // Guest-edit access is scoped by a token in X-Guest-Edit-Token, not the URL.
         .get("/guest-edit/activity", [&](auto *res, auto *req)
              { handle_get_guest_edit_activity(res, req, db); })
         .get("/guest-edit/people", [&](auto *res, auto *req)
              { handle_get_guest_edit_people(res, req, db); })
         .patch("/guest-edit/activity", [&](auto *res, auto *req)
                { handle_patch_guest_edit_activity(res, req, db, wm); })
         .get("/guest-edit/attachments", [&](auto *res, auto *req)
              { handle_get_guest_edit_attachments(res, req, db); })
         .post("/guest-edit/attachments", [&](auto *res, auto *req)
               { handle_post_guest_edit_attachment(res, req, db); })
         .get("/guest-edit/attachments/:id/download", [&](auto *res, auto *req)
              { handle_get_guest_edit_attachment(res, req, db); })
         .del("/guest-edit/attachments/:id", [&](auto *res, auto *req)
              { handle_delete_guest_edit_attachment(res, req, db); })
         .post("/guest-edit/program-images", [&](auto *res, auto *req)
               { handle_post_guest_edit_program_image(res, req, db); })
         .get("/guest-edit/program-images/:id", [&](auto *res, auto *req)
              { handle_get_guest_edit_program_image(res, req, db); })
         .del("/guest-edit/program-images/:id", [&](auto *res, auto *req)
              { handle_delete_guest_edit_program_image(res, req, db); })

         // MiData child count (auth)
         .get("/activities/:id/midata/children-count", [&](auto *res, auto *req)
              { handle_get_activity_midata_children_count(res, req, db); })
         .get("/activities/:id/midata-children-count", [&](auto *res, auto *req)
              { handle_get_activity_midata_children_count(res, req, db); })
         .get("/midata/children-counts", [&](auto *res, auto *req)
              { handle_get_midata_children_counts(res, req, db); })
         .get("/activities/:id/weather-location", [&](auto *res, auto *req)
              { handle_get_activity_weather_location(res, req, db); })
         .put("/activities/:id/weather-location", [&](auto *res, auto *req)
              { handle_put_activity_weather_location(res, req, db); })
         .get("/activities/:id/weather-expected", [&](auto *res, auto *req)
              { handle_get_activity_expected_weather(res, req, db); })
         .get("/activities/:id/evaluation", [&](auto *res, auto *req)
              { handle_get_activity_evaluation(res, req, db); })
         .put("/activities/:id/evaluation", [&](auto *res, auto *req)
              { handle_put_activity_evaluation(res, req, db); })
         .put("/activities/:id/evaluation/actuals", [&](auto *res, auto *req)
              { handle_put_activity_actuals(res, req, db); })

         // Single activity CRUD
         .get("/activities/:id", [&](auto *res, auto *req)
              { handle_get_activity(res, req, db); })
         .patch("/activities/:id", [&](auto *res, auto *req)
                { handle_patch_activity(res, req, db, wm); })
         .del("/activities/:id", [&](auto *res, auto *req)
              { handle_delete_activity(res, req, db, wm); })

         // Mail templates + send
         .get("/mail-templates", [&](auto *res, auto *req)
              { handle_get_mail_templates(res, req, db); })
         .post("/mail-templates", [&](auto *res, auto *req)
               { handle_post_mail_template(res, req, db, wm); })
         .get("/mail-templates/:department", [&](auto *res, auto *req)
              { handle_get_mail_template(res, req, db); })
         .put("/mail-templates/:department", [&](auto *res, auto *req)
              { handle_put_mail_template(res, req, db, wm); })
         .del("/mail-templates/:id", [&](auto *res, auto *req)
              { handle_delete_mail_template(res, req, db); })

         // Event templates
         .get("/event-templates", [&](auto *res, auto *req)
              { handle_get_event_templates(res, req, db); })
         .post("/event-templates", [&](auto *res, auto *req)
               { handle_post_event_template(res, req, db, wm); })
         .get("/event-templates/:department", [&](auto *res, auto *req)
              { handle_get_event_template(res, req, db); })
         .put("/event-templates/:department", [&](auto *res, auto *req)
              { handle_put_event_template(res, req, db, wm); })
         .del("/event-templates/:id", [&](auto *res, auto *req)
              { handle_delete_event_template(res, req, db, wm); })
         .get("/activities/:id/event-template-context", [&](auto *res, auto *req)
              { handle_get_event_template_context(res, req, db); })

         // Event publications (per activity)
         .get("/activities/:id/event-publication", [&](auto *res, auto *req)
              { handle_get_event_publication(res, req, db); })
         .put("/activities/:id/event-publication", [&](auto *res, auto *req)
              { handle_put_event_publication(res, req, db); })
         .del("/activities/:id/event-publication", [&](auto *res, auto *req)
              { handle_delete_event_publication(res, req, db); })

         .post("/send-mail", [&](auto *res, auto *req)
               { handle_post_send_mail(res, req, db, wm); })
         .get("/activities/:id/mail-context", [&](auto *res, auto *req)
              { handle_get_mail_composer_context(res, req, db); })
         .get("/activities/:id/sent-mails", [&](auto *res, auto *req)
              { handle_get_sent_mails(res, req, db); })
         .get("/activities/:id/mail-draft", [&](auto *res, auto *req)
              { handle_get_mail_draft(res, req, db); })
         .put("/activities/:id/mail-draft", [&](auto *res, auto *req)
              { handle_put_mail_draft(res, req, db); })
         .del("/activities/:id/mail-draft", [&](auto *res, auto *req)
              { handle_delete_mail_draft(res, req, db); })
         .get("/activities/:id/form-draft", [&](auto *res, auto *req)
              { handle_get_form_draft(res, req, db); })
         .put("/activities/:id/form-draft", [&](auto *res, auto *req)
              { handle_put_form_draft(res, req, db); })
         .del("/activities/:id/form-draft", [&](auto *res, auto *req)
              { handle_delete_form_draft(res, req, db); })

         // Bug report — creates a GitHub issue
         .post("/bug-report", [&](auto *res, auto *req)
               { handle_post_bug_report(res, req, db); })

         // ── Forms ────────────────────────────────────────────────────────────
         // Public endpoints (no auth) — must be BEFORE /activities/:id
         .get("/forms/:slug", [&](auto *res, auto *req)
              { handle_get_public_form(res, req, db); })
         .post("/forms/:slug/submit", [&](auto *res, auto *req)
               { handle_post_form_submit(res, req, db); })

         // Admin: form CRUD per activity
         .get("/activities/:id/form", [&](auto *res, auto *req)
              { handle_get_activity_form(res, req, db); })
         .post("/activities/:id/form", [&](auto *res, auto *req)
               { handle_post_activity_form(res, req, db); })
         .put("/activities/:id/form", [&](auto *res, auto *req)
              { handle_put_activity_form(res, req, db); })
         .del("/activities/:id/form", [&](auto *res, auto *req)
              { handle_delete_activity_form(res, req, db); })

         // Admin: responses & stats
         .get("/activities/:id/form/responses", [&](auto *res, auto *req)
              { handle_get_form_responses(res, req, db); })
         .get("/activities/:id/form/responses/:rid", [&](auto *res, auto *req)
              { handle_get_form_response(res, req, db); })
         .del("/activities/:id/form/responses/:rid", [&](auto *res, auto *req)
              { handle_delete_form_response(res, req, db); })
         .get("/activities/:id/form/stats", [&](auto *res, auto *req)
              { handle_get_form_stats(res, req, db); })

         // Admin: form templates
         .get("/form-templates", [&](auto *res, auto *req)
              { handle_get_form_templates(res, req, db); })
         .post("/form-templates", [&](auto *res, auto *req)
               { handle_post_form_template(res, req, db); })
         .put("/form-templates/:id", [&](auto *res, auto *req)
              { handle_put_form_template(res, req, db); })
         .del("/form-templates/:id", [&](auto *res, auto *req)
              { handle_delete_form_template(res, req, db); })

         // Idea box
         .get("/ideaBox", [&](auto *res, auto *req)
              { handle_get_ideenkiste(res, req, db); })
         .post("/ideaBox", [&](auto *res, auto *req)
               { handle_post_ideenkiste(res, req, db); })
         .put("/ideaBox/:id", [&](auto *res, auto *req)
              { handle_put_ideenkiste(res, req, db); })
         .del("/ideaBox/:id", [&](auto *res, auto *req)
              { handle_delete_ideenkiste(res, req, db); })

         // WebSocket endpoint
         .ws<WsUserData>("/ws", {.compression = uWS::SHARED_COMPRESSOR,
                                 .maxPayloadLength = 64 * 1024,
                                 .idleTimeout = 120,
                                 .upgrade = [&](auto *res, auto *req, auto *context)
                                 {
                                      std::string token = url_decode(std::string{req->getQuery("token")});
                                      WsUserData user_data;
                                      if (token.empty() && std::string{req->getQuery("guest")} != "1")
                                      {
                                           res->writeStatus("401 Unauthorized")->end("Missing WebSocket token");
                                           return;
                                      }

                                      if (!token.empty() && !wm.authenticate_upgrade(token, user_data))
                                      {
                                           res->writeStatus("401 Unauthorized")->end("Invalid WebSocket token");
                                           return;
                                      }

                                      res->template upgrade<WsUserData>(
                                          std::move(user_data),
                                          req->getHeader("sec-websocket-key"),
                                          req->getHeader("sec-websocket-protocol"),
                                          req->getHeader("sec-websocket-extensions"),
                                          context); },
                                 .open = [&](auto *ws)
                                 { wm.on_open(ws); },
                                 .message = [&](auto *ws, std::string_view message, uWS::OpCode)
                                 { wm.on_message(ws, message); },
                                 .close = [&](auto *ws, int, std::string_view)
                                 { wm.on_close(ws); }})

         .listen(8080, [&](auto *token)
                 {
            if (token) {
                 cron.start();
                 printf("[server] listening on :8080\n");
            }
            else       printf("[server] FAILED to listen on :8080\n"); })
         .run();
     cron.stop();
}
