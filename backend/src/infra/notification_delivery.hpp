#pragma once
#include <optional>
#include <string>
#include "core/models/notification.hpp"
#include "core/models/user.hpp"
#include "json.hpp"

class Database;
class WebSocketManager;

// What to tell one recipient. The mail fields are only used for the e-mail channel.
struct NotificationContent
{
    std::string category; // e.g. "material_assigned"; must match the frontend category handling
    std::string title;
    std::string message;
    std::optional<std::string> link;
    nlohmann::json payload = nlohmann::json::object();
    std::string mail_subject;
    std::string mail_body_html;
};

// Who triggered the notification and how mail may be sent on their behalf.
struct NotificationSender
{
    std::string email;       // mail is sent from this mailbox
    std::string graph_token; // delegated Microsoft Graph token; empty disables the e-mail channel
};

// Stores the notification for `recipient` and delivers it on the channels the
// recipient enabled: live (WebSocket + web push) and e-mail. Callers decide
// whether the recipient wants this category at all (u.notify_<category>) and
// skip the triggering user. Returns the stored notification, if any.
std::optional<NotificationRecord> deliver_notification(Database &db, WebSocketManager &wm,
                                                       const UserRecord &recipient,
                                                       const NotificationContent &content,
                                                       const NotificationSender &sender);
