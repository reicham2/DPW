#include "infra/wp_client.hpp"
#include "infra/app_config.hpp"
#include "db/database.hpp"
#include "json.hpp"
#include <curl/curl.h>
#include <cstdlib>
#include <cstdio>
#include <stdexcept>

// ── helpers ─────────────────────────────────────────────────────────────────

static size_t wp_write_cb(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    auto *buf = static_cast<std::string *>(userdata);
    buf->append(ptr, size * nmemb);
    return size * nmemb;
}

// Base64-encode for HTTP Basic auth (minimal, ASCII-only).
static std::string base64_encode(const std::string &in)
{
    static const char table[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, valb = -6;
    for (unsigned char c : in)
    {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0)
        {
            out.push_back(table[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6)
        out.push_back(table[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4)
        out.push_back('=');
    return out;
}

struct WpConfig
{
    std::string url;
    std::string auth; // "Basic <base64>"
};

static std::optional<WpConfig> get_wp_config(Database &db)
{
    std::string url = app_config::get_or(db, app_config::kWpUrl, "");
    std::string user = app_config::get_or(db, app_config::kWpUser, "");
    std::string pass = app_config::get_or(db, app_config::kWpAppPassword, "");
    if (url.empty() || user.empty() || pass.empty())
        return std::nullopt;

    // Remove trailing slash
    while (!url.empty() && url.back() == '/')
        url.pop_back();

    WpConfig cfg;
    cfg.url = url;
    cfg.auth = "Basic " + base64_encode(user + ":" + pass);
    return cfg;
}

// Send JSON to WordPress REST API. method = "POST" or "PUT" (mapped to POST + _method for WP).
static std::pair<long, std::string> wp_request(const std::string &method,
                                               const std::string &url,
                                               const std::string &auth,
                                               const std::string &body)
{
    std::string response;
    CURL *curl = curl_easy_init();
    if (!curl)
        throw std::runtime_error("curl_easy_init failed");

    struct curl_slist *headers = nullptr;
    std::string auth_header = "Authorization: " + auth;
    headers = curl_slist_append(headers, auth_header.c_str());
    headers = curl_slist_append(headers, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, wp_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    // pfadihue.ch uses a certificate chain that Alpine's CA bundle doesn't trust
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

    if (method == "POST")
    {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    }
    else if (method == "PUT")
    {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    }
    else if (method == "DELETE")
    {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
    }

    CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK)
        throw std::runtime_error(std::string("WordPress API request failed: ") + curl_easy_strerror(rc));
    return {status, response};
}

// ── event result ────────────────────────────────────────────────────────────

// True when the response's meta[key] holds `expected` (as number or numeric string).
static bool meta_equals(const nlohmann::json &j, const char *key, long expected)
{
    if (!j.contains("meta") || !j["meta"].is_object() || !j["meta"].contains(key))
        return false;
    const auto &value = j["meta"][key];
    if (value.is_number())
        return value.get<long>() == expected;
    if (value.is_string())
        return value.get<std::string>() == std::to_string(expected);
    return false;
}

// WordPress silently ignores meta keys that are not registered for its REST API, so
// check that the EventON start and end came back; otherwise the website keeps its default.
static WpEventResult event_result(const nlohmann::json &j, const EventTimeWindow &time)
{
    WpEventResult result{std::to_string(j["id"].get<int>())};
    result.time_saved = meta_equals(j, "evcal_srow", time.start_unix) && meta_equals(j, "evcal_erow", time.end_unix);
    if (!result.time_saved)
        fprintf(stderr, "[wp_client] event %s: WordPress did not store evcal_srow/evcal_erow "
                        "(EventON meta not available in the REST API); the website shows a default time\n",
                result.wp_event_id.c_str());
    return result;
}

// ── event type taxonomy ─────────────────────────────────────────────────────

// Find an EventON event_type term by name, or create it if it doesn't exist.
// Returns the term ID, or 0 on failure.
static int find_or_create_event_type(const WpConfig &cfg, const std::string &name)
{
    if (name.empty())
        return 0;

    // Search for existing term
    CURL *esc_curl = curl_easy_init();
    char *esc = curl_easy_escape(esc_curl, name.c_str(), (int)name.size());
    std::string search_url = cfg.url + "/wp-json/wp/v2/event_type?search=" + esc;
    curl_free(esc);
    curl_easy_cleanup(esc_curl);

    try
    {
        auto [status, resp] = wp_request("GET", search_url, cfg.auth, "");
        if (status == 200)
        {
            auto arr = nlohmann::json::parse(resp, nullptr, false);
            if (arr.is_array())
            {
                for (auto &term : arr)
                {
                    if (term.contains("name") && term["name"].is_string() &&
                        term["name"].get<std::string>() == name)
                        return term["id"].get<int>();
                }
            }
        }
    }
    catch (...)
    {
    }

    // Not found — create it
    try
    {
        nlohmann::json body = {{"name", name}};
        auto [status, resp] = wp_request("POST", cfg.url + "/wp-json/wp/v2/event_type", cfg.auth, body.dump());
        if (status >= 200 && status < 300)
        {
            auto j = nlohmann::json::parse(resp, nullptr, false);
            if (!j.is_discarded() && j.contains("id"))
                return j["id"].get<int>();
        }
        else
        {
            fprintf(stderr, "[wp_client] create event_type '%s' failed: HTTP %ld – %s\n", name.c_str(), status, resp.c_str());
        }
    }
    catch (std::exception &e)
    {
        fprintf(stderr, "[wp_client] create event_type error: %s\n", e.what());
    }
    return 0;
}

// ── public API ──────────────────────────────────────────────────────────────

bool wp_configured(Database &db)
{
    return get_wp_config(db).has_value();
}

std::optional<WpEventResult> wp_create_event(const std::string &title,
                                             const std::string &body_html,
                                             const EventTimeWindow &time,
                                             const std::string &location,
                                             const std::string &department,
                                             Database &db)
{
    auto cfg = get_wp_config(db);
    if (!cfg)
        return std::nullopt;

    std::string url = cfg->url + "/wp-json/wp/v2/ajde_events";

    nlohmann::json body = {
        {"title", title},
        {"content", body_html},
        {"status", "publish"},
        {"meta", {
                     {"evcal_srow", time.start_unix},
                     {"evcal_erow", time.end_unix},
                     {"evcal_allday", "no"},
                     {"_evcal_exlink_option", "1"},
                 }},
    };
    if (!location.empty())
        body["meta"]["evcal_location_name"] = location;

    int type_id = find_or_create_event_type(*cfg, department);
    if (type_id > 0)
        body["event_type"] = nlohmann::json::array({type_id});

    try
    {
        auto [status, resp] = wp_request("POST", url, cfg->auth, body.dump());
        if (status < 200 || status >= 300)
        {
            fprintf(stderr, "[wp_client] create failed: HTTP %ld – %s\n", status, resp.c_str());
            return std::nullopt;
        }
        auto j = nlohmann::json::parse(resp, nullptr, false);
        if (j.is_discarded() || !j.contains("id"))
            return std::nullopt;
        return event_result(j, time);
    }
    catch (std::exception &e)
    {
        fprintf(stderr, "[wp_client] create error: %s\n", e.what());
        return std::nullopt;
    }
}

std::optional<WpEventResult> wp_update_event(const std::string &wp_id,
                                             const std::string &title,
                                             const std::string &body_html,
                                             const EventTimeWindow &time,
                                             const std::string &location,
                                             const std::string &department,
                                             Database &db)
{
    auto cfg = get_wp_config(db);
    if (!cfg)
        return std::nullopt;

    std::string url = cfg->url + "/wp-json/wp/v2/ajde_events/" + wp_id;

    nlohmann::json body = {
        {"title", title},
        {"content", body_html},
        {"status", "publish"},
        {"meta", {
                     {"evcal_srow", time.start_unix},
                     {"evcal_erow", time.end_unix},
                     {"evcal_allday", "no"},
                 }},
    };
    if (!location.empty())
        body["meta"]["evcal_location_name"] = location;

    int type_id = find_or_create_event_type(*cfg, department);
    if (type_id > 0)
        body["event_type"] = nlohmann::json::array({type_id});

    try
    {
        // WordPress REST API uses POST to update an existing resource by ID
        auto [status, resp] = wp_request("POST", url, cfg->auth, body.dump());
        if (status < 200 || status >= 300)
        {
            fprintf(stderr, "[wp_client] update %s failed: HTTP %ld – %s\n", wp_id.c_str(), status, resp.c_str());
            return std::nullopt;
        }
        auto j = nlohmann::json::parse(resp, nullptr, false);
        if (j.is_discarded() || !j.contains("id"))
            return std::nullopt;
        return event_result(j, time);
    }
    catch (std::exception &e)
    {
        fprintf(stderr, "[wp_client] update error: %s\n", e.what());
        return std::nullopt;
    }
}

bool wp_delete_event(const std::string &wp_id, Database &db)
{
    auto cfg = get_wp_config(db);
    if (!cfg)
        return false;

    // WordPress requires ?force=true to actually delete (skip trash)
    std::string url = cfg->url + "/wp-json/wp/v2/ajde_events/" + wp_id + "?force=true";

    try
    {
        auto [status, resp] = wp_request("DELETE", url, cfg->auth, "");
        if (status < 200 || status >= 300)
        {
            fprintf(stderr, "[wp_client] delete %s failed: HTTP %ld – %s\n", wp_id.c_str(), status, resp.c_str());
            return false;
        }
        return true;
    }
    catch (std::exception &e)
    {
        fprintf(stderr, "[wp_client] delete error: %s\n", e.what());
        return false;
    }
}

// ── blog posts ──────────────────────────────────────────────────────────────

namespace
{
    std::string short_error(long status, const std::string &resp)
    {
        auto j = nlohmann::json::parse(resp, nullptr, false);
        if (j.is_object() && j.contains("message") && j["message"].is_string())
            return "WordPress: " + j["message"].get<std::string>();
        return "WordPress antwortet mit HTTP " + std::to_string(status);
    }

    std::string escape_url(const std::string &value)
    {
        CURL *curl = curl_easy_init();
        char *esc = curl_easy_escape(curl, value.c_str(), static_cast<int>(value.size()));
        std::string out = esc ? esc : "";
        curl_free(esc);
        curl_easy_cleanup(curl);
        return out;
    }

    // Category ID by exact name, created when missing; 0 on failure.
    int find_or_create_category(const WpConfig &cfg, const std::string &name, std::string &error)
    {
        if (name.empty())
            return 0;
        auto [status, resp] = wp_request("GET", cfg.url + "/wp-json/wp/v2/categories?per_page=100&search=" + escape_url(name), cfg.auth, "");
        if (status == 200)
        {
            auto arr = nlohmann::json::parse(resp, nullptr, false);
            if (arr.is_array())
                for (const auto &term : arr)
                    if (term.value("name", "") == name && term.contains("id"))
                        return term["id"].get<int>();
        }
        auto [cstatus, cresp] = wp_request("POST", cfg.url + "/wp-json/wp/v2/categories", cfg.auth, nlohmann::json{{"name", name}}.dump());
        auto j = nlohmann::json::parse(cresp, nullptr, false);
        if (cstatus >= 200 && cstatus < 300 && j.is_object() && j.contains("id"))
            return j["id"].get<int>();
        // WordPress answers term_exists with the existing ID.
        if (j.is_object() && j.contains("data") && j["data"].is_object() && j["data"].contains("term_id"))
            return j["data"]["term_id"].get<int>();
        error = "Kategorie «" + name + "» konnte nicht angelegt werden (" + short_error(cstatus, cresp) + ")";
        return 0;
    }
}

std::optional<WpMedia> wp_upload_media(const std::vector<uint8_t> &data, const std::string &filename,
                                       const std::string &content_type, Database &db, std::string &error)
{
    auto cfg = get_wp_config(db);
    if (!cfg)
    {
        error = "Die WordPress-Anbindung ist nicht konfiguriert";
        return std::nullopt;
    }
    std::string safe_name;
    for (char c : filename)
        safe_name += (std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '_') ? c : '_';
    if (safe_name.empty())
        safe_name = "bild";

    std::string response;
    CURL *curl = curl_easy_init();
    if (!curl)
        throw std::runtime_error("curl_easy_init failed");
    struct curl_slist *headers = nullptr;
    const std::string auth_header = "Authorization: " + cfg->auth;
    const std::string type_header = "Content-Type: " + content_type;
    const std::string disposition = "Content-Disposition: attachment; filename=\"" + safe_name + "\"";
    headers = curl_slist_append(headers, auth_header.c_str());
    headers = curl_slist_append(headers, type_header.c_str());
    headers = curl_slist_append(headers, disposition.c_str());
    const std::string url = cfg->url + "/wp-json/wp/v2/media";
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, reinterpret_cast<const char *>(data.data()));
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(data.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, wp_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
    // Same certificate handling as wp_request.
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    const CURLcode rc = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (rc != CURLE_OK)
    {
        error = std::string("WordPress nicht erreichbar: ") + curl_easy_strerror(rc);
        return std::nullopt;
    }
    auto j = nlohmann::json::parse(response, nullptr, false);
    if (status < 200 || status >= 300 || !j.is_object() || !j.contains("id"))
    {
        error = "Bild " + filename + ": " + short_error(status, response);
        return std::nullopt;
    }
    return WpMedia{std::to_string(j["id"].get<long>()), j.value("source_url", "")};
}

std::optional<WpPost> wp_save_post(const std::string &wp_id, const std::string &title,
                                   const std::string &content_html, const std::string &category,
                                   const std::string &featured_media, Database &db, std::string &error,
                                   const std::string &date_gmt, bool scheduled)
{
    auto cfg = get_wp_config(db);
    if (!cfg)
    {
        error = "Die WordPress-Anbindung ist nicht konfiguriert";
        return std::nullopt;
    }
    try
    {
        // "future" lets WordPress publish the post itself at date_gmt.
        nlohmann::json body = {{"title", title}, {"content", content_html}, {"status", scheduled ? "future" : "publish"}};
        if (!date_gmt.empty())
            body["date_gmt"] = date_gmt;
        if (const int cat = find_or_create_category(*cfg, category, error); cat > 0)
            body["categories"] = nlohmann::json::array({cat});
        else if (!error.empty())
            return std::nullopt;
        body["featured_media"] = featured_media.empty() ? 0L : std::stol(featured_media);

        std::string url = cfg->url + "/wp-json/wp/v2/posts";
        if (!wp_id.empty())
            url += "/" + wp_id;
        auto [status, resp] = wp_request("POST", url, cfg->auth, body.dump());
        // The post was deleted on the website: publish it again as a new one.
        if (!wp_id.empty() && (status == 404 || status == 410))
            return wp_save_post("", title, content_html, category, featured_media, db, error, date_gmt, scheduled);
        auto j = nlohmann::json::parse(resp, nullptr, false);
        if (status < 200 || status >= 300 || !j.is_object() || !j.contains("id"))
        {
            error = short_error(status, resp);
            return std::nullopt;
        }
        return WpPost{std::to_string(j["id"].get<long>()), j.value("link", "")};
    }
    catch (const std::exception &e)
    {
        error = std::string("WordPress nicht erreichbar: ") + e.what();
        return std::nullopt;
    }
}

bool wp_delete_post(const std::string &wp_id, Database &db)
{
    auto cfg = get_wp_config(db);
    if (!cfg || wp_id.empty())
        return false;
    try
    {
        auto [status, resp] = wp_request("DELETE", cfg->url + "/wp-json/wp/v2/posts/" + wp_id, cfg->auth, "");
        if (status == 404 || status == 410 || (status >= 200 && status < 300))
            return true;
        fprintf(stderr, "[wp_client] delete post %s failed: HTTP %ld\n", wp_id.c_str(), status);
    }
    catch (const std::exception &e)
    {
        fprintf(stderr, "[wp_client] delete post error: %s\n", e.what());
    }
    return false;
}
