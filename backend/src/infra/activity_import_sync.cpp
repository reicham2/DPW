#include "infra/activity_import_sync.hpp"
#include "db/database.hpp"
#include "infra/wp_client.hpp"
#include "utils/activity_helpers.hpp"

#include <cstdio>
#include <thread>

namespace
{
    void run_batch(const std::string &conn_str, const std::string &batch_id)
    {
        Database db(conn_str, false);
        if (!wp_configured(db))
            return;
        db.mark_activity_import_website_sync(batch_id, false);

        int deleted = 0, delete_failed = 0, created = 0, create_failed = 0, time_missing = 0;
        for (const auto &wp_id : db.list_activity_import_pending_deletions(batch_id))
        {
            if (wp_delete_event(wp_id, db))
            {
                db.remove_activity_import_pending_deletion(batch_id, wp_id);
                ++deleted;
            }
            else
                ++delete_failed;
        }
        for (const auto &event : db.list_activity_import_pending_events(batch_id))
        {
            auto time = eventon_time_window(event.date, event.start_time, event.end_time);
            if (!time)
            {
                ++create_failed;
                continue;
            }
            auto wp = wp_create_event(event.title, event.body_html, *time, event.location, event.department, db);
            // The post exists even when WordPress dropped the time fields: keep its ID so a
            // retry does not create a duplicate, and report the missing time separately.
            if (wp && db.update_event_publication_wp_id(event.activity_id, wp->wp_event_id))
            {
                ++created;
                if (!wp->time_saved)
                    ++time_missing;
            }
            else
                ++create_failed;
        }
        db.mark_activity_import_website_sync(batch_id, true);
        std::printf("[activity-import] website sync %s: %d created (%d failed, %d without EventON time), "
                    "%d removed (%d failed)\n",
                    batch_id.c_str(), created, create_failed, time_missing, deleted, delete_failed);
    }
} // namespace

ActivityImportSync::ActivityImportSync(std::string job_conn_str)
    : job_conn_str_(std::move(job_conn_str)), state_(std::make_shared<State>())
{
}

bool ActivityImportSync::start(const std::string &batch_id)
{
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (!state_->running.insert(batch_id).second)
            return false;
    }
    std::thread([conn_str = job_conn_str_, batch_id, state = state_]
                {
        try
        {
            run_batch(conn_str, batch_id);
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "[activity-import] website sync %s failed: %s\n", batch_id.c_str(), e.what());
            try
            {
                Database db(conn_str, false);
                db.mark_activity_import_website_sync(batch_id, true);
            }
            catch (const std::exception &)
            {
                // The status times out after an hour; a retry starts a new run.
            }
        }
        std::lock_guard<std::mutex> lock(state->mutex);
        state->running.erase(batch_id); })
        .detach();
    return true;
}
