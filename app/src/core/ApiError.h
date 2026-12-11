#pragma once
#include <QByteArray>
#include <QException>
#include <QString>

namespace synapse {

/// Every failure of a backend call, as an exception carried by a QFuture.
class ApiError : public QException {
public:
    enum class Kind {
        Network,          // no response (refused, DNS, TLS, dropped)
        Timeout,
        Unauthorized,     // 401 and the session could not be recovered
        RateLimited,      // 429
        Client,           // other 4xx: the message is meant for the user
        Server,           // 5xx
        InvalidResponse,  // 2xx with an unusable body
        Canceled,
    };

    ApiError() = default;
    ApiError(Kind kind, QString message, int status = 0)
        : m_kind(kind), m_message(std::move(message)), m_status(status) {}

    Kind kind() const { return m_kind; }
    int status() const { return m_status; }
    const QString& message() const { return m_message; }

    /// Worth retrying later without any change to the request.
    bool isTransient() const {
        return m_kind == Kind::Network || m_kind == Kind::Timeout ||
               m_kind == Kind::RateLimited || m_kind == Kind::Server;
    }

    void raise() const override { throw *this; }
    ApiError* clone() const override { return new ApiError(*this); }
    const char* what() const noexcept override {
        m_what = m_message.toUtf8();
        return m_what.constData();
    }

private:
    Kind m_kind = Kind::Network;
    QString m_message;
    int m_status = 0;
    mutable QByteArray m_what;
};

}  // namespace synapse
