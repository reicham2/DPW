#include "test_harness.hpp"
#include "db/database.hpp"
#include "infra/notification_delivery.hpp"
#include "infra/web_push.hpp"
#include "infra/ws_manager.hpp"
#include "test_fixtures.hpp"

#include <string>
#include <vector>

// Records what deliver_notification() does instead of touching PostgreSQL,
// WebSockets, push services or Microsoft Graph.
namespace
{
struct Calls
{
    bool create_succeeds = true;
    int created = 0;
    std::string created_category;
    std::vector<std::string> ws_messages;
    int pushes = 0;
    int mails = 0;
    std::string mail_token, mail_from, mail_to, mail_subject;

    void reset() { *this = Calls{}; }
};
Calls calls;

UserRecord recipient()
{
    UserRecord u;
    u.id = "user-1";
    u.email = "recipient@example.invalid";
    u.notify_channel_websocket = true;
    u.notify_channel_email = true;
    return u;
}

NotificationContent content()
{
    return NotificationContent{
        .category = "material_assigned",
        .title = "Material dir zugewiesen",
        .message = "Nachricht",
        .link = std::string("https://dpw.example.invalid/activities/a1"),
        .payload = {{"activity_date_display", "01.02.2027"}},
        .mail_subject = "[DPWeb] Betreff",
        .mail_body_html = "<p>Text</p>",
    };
}

const NotificationSender sender{"sender@example.invalid", "graph-token"};
}

Database::Database(const std::string &, bool) {}
Database::~Database() {}

std::optional<NotificationRecord> Database::create_notification(const std::string &user_id,
                                                                const std::string &category,
                                                                const std::string &title,
                                                                const std::string &message,
                                                                const std::optional<std::string> &link,
                                                                const nlohmann::json &payload)
{
    ++calls.created;
    calls.created_category = category;
    if (!calls.create_succeeds)
        return std::nullopt;
    NotificationRecord note;
    note.id = "note-1";
    note.user_id = user_id;
    note.category = category;
    note.title = title;
    note.message = message;
    note.link = link;
    note.payload = payload;
    note.created_at = "2027-01-01T00:00:00Z";
    return note;
}

bool Database::send_mail(const std::string &access_token, const std::string &from_email,
                         const std::vector<std::string> &to_emails, const std::vector<std::string> &,
                         const std::string &subject, const std::string &)
{
    ++calls.mails;
    calls.mail_token = access_token;
    calls.mail_from = from_email;
    calls.mail_to = to_emails.empty() ? "" : to_emails.front();
    calls.mail_subject = subject;
    return true;
}

void WebSocketManager::send_to_user_ids(const std::vector<std::string> &, const std::string &message)
{
    calls.ws_messages.push_back(message);
}

bool deliver_web_push_for_user(Database &, const UserRecord &, const NotificationRecord &)
{
    ++calls.pushes;
    return true;
}

TEST(notification_delivery_uses_all_enabled_channels)
{
    calls.reset();
    Database db("", false);
    WebSocketManager wm(db);
    auto note = deliver_notification(db, wm, recipient(), content(), sender);

    ASSERT_TRUE(note.has_value());
    ASSERT_EQ(calls.created, 1);
    ASSERT_STR_EQ(calls.created_category, "material_assigned");
    ASSERT_EQ(calls.ws_messages.size(), static_cast<size_t>(1));
    auto ws = nlohmann::json::parse(calls.ws_messages.front());
    ASSERT_STR_EQ(ws["event"].get<std::string>(), "notification");
    ASSERT_STR_EQ(ws["notification"]["id"].get<std::string>(), "note-1");
    ASSERT_EQ(calls.pushes, 1);
    ASSERT_EQ(calls.mails, 1);
    ASSERT_STR_EQ(calls.mail_token, "graph-token");
    ASSERT_STR_EQ(calls.mail_from, "sender@example.invalid");
    ASSERT_STR_EQ(calls.mail_to, "recipient@example.invalid");
    ASSERT_STR_EQ(calls.mail_subject, "[DPWeb] Betreff");
}

TEST(notification_delivery_respects_disabled_channels)
{
    calls.reset();
    Database db("", false);
    WebSocketManager wm(db);
    auto u = recipient();
    u.notify_channel_websocket = false;
    u.notify_channel_email = false;
    ASSERT_TRUE(deliver_notification(db, wm, u, content(), sender).has_value());
    ASSERT_EQ(calls.created, 1); // still listed in the in-app notification menu
    ASSERT_TRUE(calls.ws_messages.empty());
    ASSERT_EQ(calls.pushes, 0);
    ASSERT_EQ(calls.mails, 0);
}

TEST(notification_delivery_skips_mail_without_token_address_or_subject)
{
    Database db("", false);
    WebSocketManager wm(db);

    calls.reset();
    deliver_notification(db, wm, recipient(), content(), NotificationSender{"sender@example.invalid", ""});
    ASSERT_EQ(calls.mails, 0);
    ASSERT_EQ(calls.pushes, 1);

    calls.reset();
    auto no_address = recipient();
    no_address.email.clear();
    deliver_notification(db, wm, no_address, content(), sender);
    ASSERT_EQ(calls.mails, 0);

    calls.reset();
    auto no_subject = content();
    no_subject.mail_subject.clear();
    deliver_notification(db, wm, recipient(), no_subject, sender);
    ASSERT_EQ(calls.mails, 0);
}

TEST(notification_delivery_sends_nothing_when_storing_fails)
{
    calls.reset();
    calls.create_succeeds = false;
    Database db("", false);
    WebSocketManager wm(db);
    ASSERT_FALSE(deliver_notification(db, wm, recipient(), content(), sender).has_value());
    ASSERT_TRUE(calls.ws_messages.empty());
    ASSERT_EQ(calls.pushes, 0);
    ASSERT_EQ(calls.mails, 0);
}

TEST(notification_delivery_skips_mail_when_feature_disabled)
{
    calls.reset();
    test_app_settings()["features.notification_mail"] = "false";
    Database db("", false);
    WebSocketManager wm(db);
    auto note = deliver_notification(db, wm, recipient(), content(), sender);
    test_app_settings().erase("features.notification_mail");

    ASSERT_TRUE(note.has_value());
    ASSERT_EQ(calls.ws_messages.size(), static_cast<size_t>(1));
    ASSERT_EQ(calls.pushes, 1);
    ASSERT_EQ(calls.mails, 0);
}
