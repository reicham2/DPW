#include "infra/camp_website_sync.hpp"
#include "db/database.hpp"
#include "infra/app_config.hpp"
#include "infra/wp_client.hpp"
#include "utils/camp_website.hpp"
#include <cstdio>
#include <functional>
#include <map>
#include <thread>

namespace
{
    // superseded() is true when another publish request arrived meanwhile; the
    // post then stays "pending" until the follow-up run has finished.
    void publish(const std::string &conn_str, const std::string &camp_id, const std::string &post_id,
                 const std::function<bool()> &superseded)
    {
        Database db(conn_str, false);
        auto post = db.camp_get_row("camp_posts", camp_id, post_id);
        if (post.is_null())
            return;
        const auto blocks = post.value("blocks", nlohmann::json::array());
        const std::string cover = post["cover_image_id"].is_string() ? post["cover_image_id"].get<std::string>() : "";

        // Images used by the post (galleries and preview image), in order.
        std::set<std::string> used;
        std::string first_gallery_image;
        for (const auto &b : blocks)
            if (b.value("type", "") == "images")
                for (const auto &id : b.value("image_ids", nlohmann::json::array()))
                    if (id.is_string())
                    {
                        used.insert(id.get<std::string>());
                        if (first_gallery_image.empty())
                            first_gallery_image = id.get<std::string>();
                    }
        if (!cover.empty())
            used.insert(cover);

        // Upload images that have no copy in the media library yet.
        std::map<std::string, CampWpMediaRef> media;
        for (const auto &img : db.camp_post_images_for_wp(post_id))
        {
            if (!used.count(img.id))
                continue;
            if (!img.wp_media_id.empty())
            {
                media[img.id] = {img.wp_media_id, img.wp_media_url};
                continue;
            }
            auto data = db.get_camp_post_image(camp_id, img.id);
            if (!data)
                continue;
            std::string error;
            auto uploaded = wp_upload_media(data->data, img.filename, img.content_type, db, error);
            if (!uploaded)
            {
                db.set_camp_post_wp(post_id, "failed", error);
                return;
            }
            db.set_camp_post_image_wp(img.id, uploaded->id, uploaded->url);
            media[img.id] = {uploaded->id, uploaded->url};
        }

        const std::string featured_id = media.count(cover) ? cover : first_gallery_image;
        const std::string featured = media.count(featured_id) ? media[featured_id].id : "";
        const std::string category = app_config::get_or(db, app_config::kWpBlogCategory, "Lagerdraht");
        const auto date = db.camp_post_wp_date(post_id);
        std::string error;
        auto saved = wp_save_post(post.value("wp_post_id", ""), post.value("title", ""),
                                  camp_post_wp_html(blocks, media), category, featured, db, error,
                                  date ? date->date_gmt : "", date && date->future);
        if (!saved)
        {
            db.set_camp_post_wp(post_id, "failed", error.empty() ? "Veröffentlichen fehlgeschlagen" : error);
            return;
        }
        db.set_camp_post_wp(post_id, superseded() ? "pending" : "published", "", saved->id, saved->link);
        std::printf("[camp-website] post %s published as WordPress post %s\n", post_id.c_str(), saved->id.c_str());
    }
} // namespace

CampWebsiteSync::CampWebsiteSync(std::string job_conn_str)
    : job_conn_str_(std::move(job_conn_str)), state_(std::make_shared<State>())
{
}

bool CampWebsiteSync::start(const std::string &camp_id, const std::string &post_id)
{
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (!state_->running.insert(post_id).second)
        {
            state_->rerun.insert(post_id);
            return false;
        }
    }
    std::thread([conn_str = job_conn_str_, camp_id, post_id, state = state_]
                {
        for (;;)
        {
            try
            {
                publish(conn_str, camp_id, post_id, [&state, &post_id]
                        {
                    std::lock_guard<std::mutex> lock(state->mutex);
                    return state->rerun.count(post_id) > 0; });
            }
            catch (const std::exception &e)
            {
                std::fprintf(stderr, "[camp-website] post %s failed: %s\n", post_id.c_str(), e.what());
                try
                {
                    Database db(conn_str, false);
                    db.set_camp_post_wp(post_id, "failed", "Interner Fehler beim Veröffentlichen");
                }
                catch (const std::exception &)
                {
                }
            }
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->rerun.erase(post_id) == 0)
            {
                state->running.erase(post_id);
                return;
            }
        } })
        .detach();
    return true;
}
