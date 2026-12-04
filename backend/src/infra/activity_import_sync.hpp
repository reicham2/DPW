#pragma once
#include <memory>
#include <mutex>
#include <set>
#include <string>

// Pushes Events of imported activities to WordPress/EventON, and removes the website
// events of undone imports, on a background thread with its own database connection
// so that many slow WordPress requests never block the HTTP loop.
class ActivityImportSync
{
public:
    explicit ActivityImportSync(std::string job_conn_str);

    // Starts a run for the batch. If one is already running, the batch runs once more
    // after it (so new work such as an undo is not missed) and this returns false.
    bool start(const std::string &batch_id);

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
