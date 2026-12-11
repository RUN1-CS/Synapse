#pragma once
#include <QAbstractListModel>
#include <optional>

#include "data/Dtos.h"

namespace synapse {

/// Messages of one conversation, newest first (row 0 = newest), so a bottom-to-top
/// ListView needs no scroll compensation when older pages are appended.
/// Layout: unconfirmed local messages (pending/failed) first, then server messages
/// by descending id.
class MessageModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role {
        MessageIdRole = Qt::UserRole + 1,
        TextRole,
        MineRole,
        SenderRole,
        AvatarUrlRole,
        UserIdRole,
        StateRole,
        TimeTextRole,
        ClientIdRole,
        FailureRole,
    };
    explicit MessageModel(qint64 selfUserId, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : m_items.size(); }
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// `ascending` is a server page (oldest first). Replaces all server messages, keeps local ones.
    void setHistory(const QList<Message>& ascending);
    /// Adds a page of older messages (oldest first); duplicates are skipped.
    void appendOlder(const QList<Message>& ascending);
    /// Inserts a server message in id order, or updates it. A local message with the
    /// same clientMessageId is replaced. Returns true if a row was added.
    bool insertServer(const Message& m);

    void addLocal(const Message& m);
    bool updateLocal(const QString& clientId, DeliveryState state, const QString& reason = {});
    bool removeLocal(const QString& clientId);
    std::optional<Message> local(const QString& clientId) const;
    QList<Message> localMessages() const;

    void applyStatus(const MessageStatusEvent& e);

    std::optional<qint64> newestServerId() const;
    std::optional<qint64> oldestServerId() const;
    /// Newest message from somebody else.
    std::optional<qint64> newestIncomingId() const;
    bool containsServerId(qint64 id) const { return indexOfServer(id) >= 0; }
    int serverCount() const { return m_items.size() - localCount(); }
    const QList<Message>& items() const { return m_items; }
    void clear();

    static QString stateName(DeliveryState s);

private:
    int localCount() const;
    int indexOfServer(qint64 id) const;
    int indexOfLocal(const QString& clientId) const;
    qint64 m_self;
    QList<Message> m_items;
};

}  // namespace synapse
