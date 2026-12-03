#include "infra/activity_import_sync.hpp"
#include "db/database.hpp"
#include "infra/wp_client.hpp"

#include <cstdio>
#include <ctime>
#include <thread>

namespace
{
    // "YYYY-MM-DD" + "HH:MM" in the server's local time zone (TZ=Europe/Zurich in the container),
    // as for manually published Events.
    long local_unix(const std::string &date, const std::string &time)
    {
        struct tm t{};
        if (std::sscanf(date.c_str(), "%d-%d-%d", &t.tm_year, &t.tm_mon, &t.tm_mday) == 3)
        {
            t.tm_year -= 1900;
            t.tm_mon -= 1;
        }
        if (time.size() >= 5)
            std::sscanf(time.c_str(), "%d:%d", &t.tm_hour, &t.tm_min);
        t.tm_isdst = -1;
        return static_cast<long>(mktime(&t));
    }

    void run_batch(const std::string &conn_str, const std::string &batch_id)
    {
        Database db(conn_str, false);
        if (!wp_configured(db))
            return;
        db.mark_activity_import_website_sync(batch_id, false);

        int deleted = 0, delete_failed = 0, created = 0, create_failed = 0;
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
            auto wp = wp_create_event(event.title, event.body_html, local_unix(event.date, event.start_time),
                                      local_unix(event.date, event.end_time), event.location, event.department, db);
            if (wp && db.update_event_publication_wp_id(event.activity_id, wp->wp_event_id))
                ++created;
            else
                ++create_failed;
        }
        db.mark_activity_import_website_sync(batch_id, true);
        std::printf("[activity-import] website sync %s: %d created (%d failed), %d removed (%d failed)\n",
                    batch_id.c_str(), created, create_failed, deleted, delete_failed);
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
