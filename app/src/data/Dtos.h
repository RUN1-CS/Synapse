#pragma once
#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QMetaType>
#include <QObject>
#include <QString>
#include <optional>

namespace synapse {

/// A person, as returned by auth and the user directory. Also a QML value type.
class User {
    Q_GADGET
    Q_PROPERTY(qint64 id MEMBER id)
    Q_PROPERTY(QString username MEMBER username)
    Q_PROPERTY(QString displayName MEMBER displayName)
    Q_PROPERTY(QString avatarUrl MEMBER avatarUrl)
    Q_PROPERTY(QString bio MEMBER bio)
    Q_PROPERTY(QString friendStatus MEMBER friendStatus)
    Q_PROPERTY(bool muted MEMBER muted)
    Q_PROPERTY(bool blocked MEMBER blocked)
    Q_PROPERTY(bool blockedByUser MEMBER blockedByUser)
public:
    qint64 id = 0;
    QString username;
    QString displayName;
    QString avatarUrl;  // absolute, empty = none
    QString bio;
    QString friendStatus = QStringLiteral("none");  // none | incoming | outgoing | accepted
    bool muted = false;
    bool blocked = false;
    bool blockedByUser = false;

    bool isValid() const { return id != 0; }
    static User fromJson(const QJsonObject& o, const QString& origin);
    QJsonObject toJson() const;
};

struct Conversation {
    qint64 id = 0;
    qint64 userId = 0;
    QString username;
    QString displayName;
    QString avatarUrl;
    std::optional<QString> latestContent;
    qint64 latestUserId = 0;
    QString latestDisplayName;
    QDateTime latestCreatedAt;

    static Conversation fromJson(const QJsonObject& o, const QString& origin);
};

/// Delivery lifecycle of one message. Order matters: Sent < Delivered < Read.
enum class DeliveryState { Pending, Failed, Sent, Delivered, Read };
DeliveryState deliveryStateFromString(const QString& s);

struct Message {
    qint64 id = 0;  // 0 while the server has not accepted it yet
    qint64 conversationId = 0;
    qint64 userId = 0;
    QString username;
    QString displayName;
    QString avatarUrl;
    QString clientMessageId;
    QString content;
    QDateTime createdAt;
    DeliveryState state = DeliveryState::Sent;
    QString failureReason;

    bool isLocal() const { return state == DeliveryState::Pending || state == DeliveryState::Failed; }
    static Message fromJson(const QJsonObject& o, const QString& origin);
};

struct MessageStatusEvent {
    qint64 messageId = 0;
    qint64 conversationId = 0;
    DeliveryState state = DeliveryState::Sent;
    static MessageStatusEvent fromJson(const QJsonObject& o);
};

struct NotificationItem {
    qint64 id = 0;
    QString type;  // "message" | "friend_request"
    User actor;
    qint64 friendRequestId = 0;
    qint64 conversationId = 0;
    QDateTime createdAt;

    static NotificationItem fromJson(const QJsonObject& o, const QString& origin);
};

struct SessionInfo {
    QString id;
    QDateTime createdAt;
    QDateTime lastUsedAt;
    QDateTime expiresAt;
    QString userAgent;
    bool current = false;

    static SessionInfo fromJson(const QJsonObject& o);
};

}  // namespace synapse

Q_DECLARE_METATYPE(synapse::User)
Q_DECLARE_METATYPE(synapse::Message)
Q_DECLARE_METATYPE(synapse::MessageStatusEvent)
