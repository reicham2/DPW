#include "infra/notification_delivery.hpp"
#include "db/database.hpp"
#include "infra/app_config.hpp"
#include "infra/web_push.hpp"
#include "infra/ws_manager.hpp"
#include "utils/activity_helpers.hpp"

std::optional<NotificationRecord> deliver_notification(Database &db, WebSocketManager &wm,
                                                       const UserRecord &recipient,
                                                       const NotificationContent &content,
                                                       const NotificationSender &sender)
{
    auto note = db.create_notification(recipient.id, content.category, content.title,
                                       content.message, content.link, content.payload);
    if (!note)
        return std::nullopt;

    if (recipient.notify_channel_websocket)
    {
        nlohmann::json ws_msg = {{"event", "notification"}, {"notification", notification_to_json(*note)}};
        wm.send_to_user_ids({recipient.id}, ws_msg.dump());
        deliver_web_push_for_user(db, recipient, *note);
    }

    if (recipient.notify_channel_email && !sender.graph_token.empty() && !recipient.email.empty() &&
        !content.mail_subject.empty() &&
        app_config::feature_enabled(db, app_config::kFeatureNotificationMail))
    {
        db.send_mail(sender.graph_token, sender.email, {recipient.email}, {},
                     content.mail_subject, content.mail_body_html);
    }
    return note;
}
