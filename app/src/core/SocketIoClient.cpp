#include "SocketIoClient.h"

#include <QJsonDocument>
#include <QNetworkRequest>
#include <QWebSocket>

#include "HttpClient.h"

namespace synapse {

SocketIoClient::SocketIoClient(QObject* parent) : QObject(parent) {
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, [this] { finish(QStringLiteral("ping timeout")); });
}

SocketIoClient::~SocketIoClient() {
    dropSocket();
}

QUrl SocketIoClient::engineUrl(const QUrl& baseUrl) {
    QUrl url = baseUrl;
    url.setScheme(baseUrl.scheme() == QLatin1String("https") ? QStringLiteral("wss") : QStringLiteral("ws"));
    QString path = url.path();
    while (path.endsWith('/')) path.chop(1);
    url.setPath(path + QStringLiteral("/socket.io/"));
    url.setQuery(QStringLiteral("EIO=4&transport=websocket"));
    return url;
}

void SocketIoClient::open(const QUrl& baseUrl, const QJsonObject& auth) {
    close();
    m_auth = auth;
    m_state = State::Opening;
    m_ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    connect(m_ws, &QWebSocket::textMessageReceived, this, &SocketIoClient::onText);
    connect(m_ws, &QWebSocket::disconnected, this, [this] { finish(QStringLiteral("transport closed")); });
    const auto onError = [this] { finish(m_ws ? m_ws->errorString() : QStringLiteral("transport error")); };
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(m_ws, &QWebSocket::errorOccurred, this, onError);
#else
    connect(m_ws, QOverload<QAbstractSocket::SocketError>::of(&QWebSocket::error), this, onError);
#endif
    QNetworkRequest req(engineUrl(baseUrl));
    req.setHeader(QNetworkRequest::UserAgentHeader, HttpClient::userAgent());
    m_ws->open(req);
}

void SocketIoClient::close() {
    const bool had = m_state != State::Closed;
    m_state = State::Closed;
    m_watchdog.stop();
    dropSocket();
    if (had) failAcks();
}

void SocketIoClient::dropSocket() {
    if (!m_ws) return;
    QWebSocket* ws = m_ws;
    m_ws = nullptr;
    ws->disconnect(this);
    ws->abort();
    ws->deleteLater();
}

void SocketIoClient::failAcks() {
    const auto pending = m_acks;
    m_acks.clear();
    for (auto it = pending.begin(); it != pending.end(); ++it) {
        if (it->timer) {
            it->timer->stop();
            it->timer->deleteLater();
        }
        if (it->callback) it->callback(false, {});
    }
}

void SocketIoClient::finish(const QString& reason) {
    if (m_state == State::Closed) return;
    const bool wasConnected = m_state == State::Connected;
    m_state = State::Closed;
    m_watchdog.stop();
    dropSocket();
    failAcks();
    emit closed(wasConnected, reason);
}

void SocketIoClient::armWatchdog() {
    m_watchdog.start(m_pingIntervalMs + m_pingTimeoutMs + 1000);
}

void SocketIoClient::onText(const QString& text) {
    if (text.isEmpty()) return;
    onEnginePacket(text);
}

void SocketIoClient::onEnginePacket(const QString& text) {
    switch (text.at(0).toLatin1()) {
    case '0': {  // open
        const QJsonObject open = QJsonDocument::fromJson(text.mid(1).toUtf8()).object();
        m_pingIntervalMs = open.value(QLatin1String("pingInterval")).toInt(25000);
        m_pingTimeoutMs = open.value(QLatin1String("pingTimeout")).toInt(20000);
        armWatchdog();
        QString connect = QStringLiteral("40");
        if (!m_auth.isEmpty()) connect += QString::fromUtf8(QJsonDocument(m_auth).toJson(QJsonDocument::Compact));
        if (m_ws) m_ws->sendTextMessage(connect);
        break;
    }
    case '1':  // close
        finish(QStringLiteral("server closed"));
        break;
    case '2':  // ping -> pong
        if (m_ws) m_ws->sendTextMessage(QStringLiteral("3"));
        armWatchdog();
        break;
    case '4':
        onSocketPacket(text.mid(1));
        break;
    default:
        break;  // pong/upgrade/noop: nothing to do on a websocket-only connection
    }
}

void SocketIoClient::onSocketPacket(const QString& p) {
    if (p.isEmpty()) return;
    const char type = p.at(0).toLatin1();
    QString rest = p.mid(1);

    switch (type) {
    case '0':  // CONNECT ok
        if (m_state == State::Opening) {
            m_state = State::Connected;
            emit connected();
        }
        return;
    case '1':  // DISCONNECT
        finish(QStringLiteral("server disconnect"));
        return;
    case '4': {  // CONNECT_ERROR
        const QJsonObject err = QJsonDocument::fromJson(rest.toUtf8()).object();
        finish(err.value(QLatin1String("message")).toString(QStringLiteral("connect error")));
        return;
    }
    case '2':    // EVENT
    case '3': {  // ACK
        int i = 0;
        while (i < rest.size() && rest.at(i).isDigit()) ++i;
        const bool hasId = i > 0;
        const int id = hasId ? rest.left(i).toInt() : -1;
        const QJsonArray args = QJsonDocument::fromJson(rest.mid(i).toUtf8()).array();
        if (type == '3') {
            const auto it = m_acks.find(id);
            if (it == m_acks.end()) return;
            const PendingAck pending = *it;
            m_acks.erase(it);
            if (pending.timer) {
                pending.timer->stop();
                pending.timer->deleteLater();
            }
            if (pending.callback) pending.callback(true, args);
            return;
        }
        if (args.isEmpty()) return;
        if (hasId && m_ws) m_ws->sendTextMessage(QStringLiteral("43%1[]").arg(id));
        QJsonArray payload = args;
        const QString name = payload.takeAt(0).toString();
        emit event(name, payload);
        return;
    }
    default:
        return;
    }
}

bool SocketIoClient::emitEvent(const QString& name, const QJsonValue& payload, Ack ack, int ackTimeoutMs) {
    if (m_state != State::Connected || !m_ws) return false;
    QJsonArray arr{name};
    if (!payload.isUndefined() && !payload.isNull()) arr.append(payload);
    QString packet = QStringLiteral("42");
    if (ack) {
        const int id = m_nextAckId++;
        packet += QString::number(id);
        auto* timer = new QTimer(this);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [this, id] {
            const auto it = m_acks.find(id);
            if (it == m_acks.end()) return;
            const PendingAck pending = *it;
            m_acks.erase(it);
            if (pending.timer) pending.timer->deleteLater();
            if (pending.callback) pending.callback(false, {});
        });
        timer->start(ackTimeoutMs);
        m_acks.insert(id, {std::move(ack), timer});
    }
    packet += QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    m_ws->sendTextMessage(packet);
    return true;
}

}  // namespace synapse
