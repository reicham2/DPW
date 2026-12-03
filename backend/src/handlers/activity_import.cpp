#include "handlers/handler_deps.hpp"
#include "handlers/handlers.hpp"
#include "infra/audit.hpp"
#include "infra/activity_import_sync.hpp"
#include "infra/wp_client.hpp"
#include "utils/activity_import.hpp"

#include <functional>
#include <memory>

// ── Activity import from the annual Excel date list (admin only) ────────────

namespace
{
    constexpr std::size_t kMaxImportBodyBytes = 2 * 1024 * 1024;
    constexpr int kImportBatchListLimit = 20;

    std::vector<std::string> department_names(Database &db)
    {
        std::vector<std::string> names;
        for (const auto &department : db.list_departments())
            names.push_back(department.name);
        return names;
    }

    // Collects a bounded JSON request body and passes the parsed object to `handle`.
    void with_json_body(HttpRes *res, std::function<void(const nlohmann::json &)> handle)
    {
        auto body = std::make_shared<std::string>();
        auto rejected = std::make_shared<bool>(false);
        res->onAborted([] {});
        res->onData([res, body, rejected, handle = std::move(handle)](std::string_view chunk, bool last)
                    {
            if (*rejected)
                return;
            if (chunk.size() > kMaxImportBodyBytes - body->size())
            {
                *rejected = true;
                send_json(res, 413, R"({"error":"Die Anfrage ist zu gross"})");
                return;
            }
            body->append(chunk.data(), chunk.size());
            if (!last)
                return;
            auto json = nlohmann::json::parse(*body, nullptr, false);
            if (!json.is_object())
            {
                send_json(res, 400, R"({"error":"Ungültiges JSON"})");
                return;
            }
            handle(json); });
    }

    void bump_activity_caches(Database &db)
    {
        cache_bump_version(db, "activities");
        cache_bump_version(db, "activity");
    }
} // namespace

// GET /admin/activity-import/config
void handle_get_activity_import_config(HttpRes *res, HttpReq *req, Database &db)
{
    try
    {
        if (!require_admin(res, req, db))
            return;
        auto out = activity_import_config_to_json(db.get_activity_import_config());
        nlohmann::json with_default = nlohmann::json::array();
        for (const auto &[department, tpl] : db.default_event_templates())
            with_default.push_back(department);
        out["wp_configured"] = wp_configured(db);
        out["default_event_template_departments"] = with_default;
        send_json(res, 200, out.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "activity import config", e);
    }
}

// PUT /admin/activity-import/config
void handle_put_activity_import_config(HttpRes *res, HttpReq *req, Database &db)
{
    if (!require_admin(res, req, db))
        return;
    with_json_body(res, [res, &db](const nlohmann::json &body)
                   {
        try
        {
            std::string error;
            auto config = parse_activity_import_config(body, department_names(db), error);
            if (!config)
            {
                send_json(res, 400, nlohmann::json{{"error", error}}.dump());
                return;
            }
            auto previous = activity_import_config_to_json(db.get_activity_import_config());
            db.replace_activity_import_config(*config);
            auto saved = activity_import_config_to_json(db.get_activity_import_config());
            audit_record_change(res, previous, saved);
            send_json(res, 200, saved.dump());
        }
        catch (std::exception &e)
        {
            send_internal_error(res, "activity import config", e);
        } });
}

// POST /admin/activity-import/preview — marks rows that already exist; changes nothing.
void handle_post_activity_import_preview(HttpRes *res, HttpReq *req, Database &db)
{
    if (!require_admin(res, req, db))
        return;
    with_json_body(res, [res, &db](const nlohmann::json &body)
                   {
        try
        {
            std::string error;
            auto items = parse_activity_import_items(body.value("items", nlohmann::json()), department_names(db),
                                                     error, false);
            if (!items)
            {
                send_json(res, 400, nlohmann::json{{"error", error}}.dump());
                return;
            }
            auto duplicates = db.find_activity_import_duplicates(*items);
            nlohmann::json out = nlohmann::json::array();
            for (std::size_t i = 0; i < items->size(); ++i)
            {
                auto entry = activity_import_item_to_json((*items)[i]);
                entry["duplicate"] = static_cast<bool>(duplicates[i]);
                out.push_back(entry);
            }
            send_json(res, 200, nlohmann::json{{"items", out}}.dump());
        }
        catch (std::exception &e)
        {
            send_internal_error(res, "activity import preview", e);
        } });
}

// POST /admin/activity-import — creates the confirmed activities as one import batch.
void handle_post_activity_import(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm,
                                 ActivityImportSync &sync)
{
    auto admin = require_admin(res, req, db);
    if (!admin)
        return;
    UserRecord user = *admin;
    with_json_body(res, [res, &db, &wm, &sync, user](const nlohmann::json &body)
                   {
        try
        {
            std::string error;
            auto items = parse_activity_import_items(body.value("items", nlohmann::json()), department_names(db), error);
            if (!items)
            {
                send_json(res, 400, nlohmann::json{{"error", error}}.dump());
                return;
            }
            if (items->empty())
            {
                send_json(res, 400, R"({"error":"Keine Aktivitäten zum Importieren ausgewählt"})");
                return;
            }
            std::string file_name = body.contains("file_name") && body["file_name"].is_string()
                                        ? trim_ascii(body["file_name"].get<std::string>())
                                        : "";
            if (file_name.size() > kActivityImportMaxFileNameLength)
                file_name.resize(kActivityImportMaxFileNameLength);
            std::string user_name = user.display_name.empty() ? user.email : user.display_name;
            if (body.contains("publish_events") && !body["publish_events"].is_boolean())
            {
                send_json(res, 400, R"({"error":"publish_events muss true oder false sein"})");
                return;
            }
            const bool publish_events = body.value("publish_events", false);
            if (publish_events && !wp_configured(db))
            {
                send_json(res, 400, R"({"error":"Die WordPress-Anbindung ist nicht konfiguriert; Events können nicht veröffentlicht werden"})");
                return;
            }

            auto result = db.create_activity_import(file_name, user.id, user_name, *items, publish_events,
                                                    publish_events ? db.default_event_templates()
                                                                   : std::map<std::string, EventTemplate>{});
            if (publish_events && !result.batch_id.empty())
                sync.start(result.batch_id);
            for (const auto &activity : result.created)
                wm.broadcast_activity_created(activity);
            bump_activity_caches(db);
            audit_record_change(res, nlohmann::json::object(),
                                {{"batch_id", result.batch_id}, {"file_name", file_name},
                                 {"created", result.created.size()}, {"skipped", result.skipped},
                                 {"publish_events", publish_events}});
            send_json(res, 201, nlohmann::json{{"batch_id", result.batch_id.empty() ? nlohmann::json(nullptr) : nlohmann::json(result.batch_id)},
                                               {"created_count", result.created.size()},
                                               {"skipped_count", result.skipped},
                                               {"publish_events", publish_events},
                                               {"undo_days", kActivityImportUndoDays}}
                                    .dump());
        }
        catch (std::exception &e)
        {
            send_internal_error(res, "activity import", e);
        } });
}

// GET /admin/activity-import/batches
void handle_get_activity_import_batches(HttpRes *res, HttpReq *req, Database &db)
{
    try
    {
        if (!require_admin(res, req, db))
            return;
        nlohmann::json out = nlohmann::json::array();
        for (const auto &batch : db.list_activity_import_batches(kImportBatchListLimit, kActivityImportUndoDays))
            out.push_back(activity_import_batch_to_json(batch));
        send_json(res, 200, nlohmann::json{{"batches", out}, {"undo_days", kActivityImportUndoDays}}.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "activity import batches", e);
    }
}

// POST /admin/activity-import/batches/:id/undo — permanently deletes every activity of the batch.
void handle_post_activity_import_undo(HttpRes *res, HttpReq *req, Database &db, WebSocketManager &wm,
                                      ActivityImportSync &sync)
{
    std::string batch_id = url_decode(std::string{req->getParameter("id")});
    auto admin = require_admin(res, req, db);
    if (!admin)
        return;
    try
    {
        if (!is_uuid_format(batch_id))
        {
            send_json(res, 404, R"({"error":"Import nicht gefunden"})");
            return;
        }
        std::string user_name = admin->display_name.empty() ? admin->email : admin->display_name;
        auto result = db.undo_activity_import(batch_id, user_name, kActivityImportUndoDays);
        using Status = Database::ActivityImportUndoStatus;
        if (result.status == Status::NotFound)
        {
            send_json(res, 404, R"({"error":"Import nicht gefunden"})");
            return;
        }
        if (result.status == Status::AlreadyUndone)
        {
            send_json(res, 409, R"({"error":"Dieser Import wurde bereits rückgängig gemacht"})");
            return;
        }
        if (result.status == Status::Expired)
        {
            send_json(res, 409, R"({"error":"Ein Import kann nur innerhalb von 14 Tagen rückgängig gemacht werden"})");
            return;
        }
        for (const auto &activity : result.deleted)
            wm.broadcast_activity_deleted(activity);
        bump_activity_caches(db);
        const auto website_events = db.list_activity_import_pending_deletions(batch_id).size();
        if (website_events > 0 && wp_configured(db))
            sync.start(batch_id);
        audit_record_change(res, {{"batch_id", batch_id}},
                            {{"batch_id", batch_id}, {"deleted", result.deleted.size()}, {"website_events", website_events}});
        send_json(res, 200, nlohmann::json{{"deleted_count", result.deleted.size()},
                                           {"website_events_to_remove", website_events}}
                                .dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "activity import undo", e);
    }
}

// POST /admin/activity-import/batches/:id/website-sync — retries creating missing website
// events (or removing those of an undone import) in the background.
void handle_post_activity_import_website_sync(HttpRes *res, HttpReq *req, Database &db, ActivityImportSync &sync)
{
    std::string batch_id = url_decode(std::string{req->getParameter("id")});
    if (!require_admin(res, req, db))
        return;
    try
    {
        if (!is_uuid_format(batch_id) || !db.activity_import_batch_exists(batch_id))
        {
            send_json(res, 404, R"({"error":"Import nicht gefunden"})");
            return;
        }
        if (!wp_configured(db))
        {
            send_json(res, 409, R"({"error":"Die WordPress-Anbindung ist nicht konfiguriert"})");
            return;
        }
        bool started = sync.start(batch_id);
        send_json(res, 200, nlohmann::json{{"started", started}}.dump());
    }
    catch (std::exception &e)
    {
        send_internal_error(res, "activity import website sync", e);
    }
}
