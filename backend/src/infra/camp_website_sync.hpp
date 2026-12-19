#pragma once
#include <memory>
#include <mutex>
#include <set>
#include <string>

// Publishes a Lagerdraht as WordPress blog post (uploads its images to the media
// library, then creates or updates the post) on a background thread with its own
// database connection, so slow uploads never block the HTTP loop. Progress is
// stored in camp_posts.wp_status ('pending' -> 'published' / 'failed').
class CampWebsiteSync
{
public:
    explicit CampWebsiteSync(std::string job_conn_str);

    // Starts a run for the post. If one is already running, it runs once more
    // afterwards (so the latest edit is published) and this returns false.
    bool start(const std::string &camp_id, const std::string &post_id);

private:
    struct State
    {
        std::mutex mutex;
        std::set<std::string> running;
        std::set<std::string> rerun;
    };
    std::string job_conn_str_;
    std::shared_ptr<State> state_;
};
