#pragma once
#include <QFuture>
#include <QFutureWatcher>
#include <QMetaObject>
#include <QPromise>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>

#include "ApiError.h"

namespace synapse {

/// Producer side of a QFuture that can be copied into callbacks.
template <class T>
class Deferred {
public:
    Deferred() : m_promise(std::make_shared<QPromise<T>>()) { m_promise->start(); }

    QFuture<T> future() const { return m_promise->future(); }

    template <class U = T>
    void resolve(U&& value) const {
        m_promise->addResult(std::forward<U>(value));
        m_promise->finish();
    }
    void reject(const ApiError& error) const {
        m_promise->setException(std::make_exception_ptr(error));
        m_promise->finish();
    }

private:
    std::shared_ptr<QPromise<T>> m_promise;
};

template <>
class Deferred<void> {
public:
    Deferred() : m_promise(std::make_shared<QPromise<void>>()) { m_promise->start(); }
    QFuture<void> future() const { return m_promise->future(); }
    void resolve() const { m_promise->finish(); }
    void reject(const ApiError& error) const {
        m_promise->setException(std::make_exception_ptr(error));
        m_promise->finish();
    }

private:
    std::shared_ptr<QPromise<void>> m_promise;
};


namespace detail {
template <class T>
struct OkOf {
    using type = std::function<void(const T&)>;
};
template <>
struct OkOf<void> {
    using type = std::function<void()>;
};
}  // namespace detail

/// A QFuture with `then(context, ok).onFailed(context, fail)` that is safe on Qt 6.4.
///
/// QFuture::then(context, ...) in Qt 6.4 asserts (debug) or misbehaves (release) when the context
/// object is destroyed before the future finishes -- which happens whenever a screen or session is
/// closed with a request in flight. Here the continuation is carried by a QFutureWatcher that is a
/// child of the context, so it simply disappears with it. Handlers run on the context's thread, never
/// synchronously inside then()/onFailed(), and exactly one of ok/fail runs. A future whose producer
/// vanished reports ApiError::Kind::Canceled.
template <class T>
class Task {
public:
    using Ok = typename detail::OkOf<T>::type;
    using Fail = std::function<void(const ApiError&)>;

    Task() = default;
    Task(QFuture<T> future) : m_s(std::make_shared<State>()) { m_s->future = std::move(future); }  // NOLINT: implicit on purpose

    QFuture<T> future() const { return m_s ? m_s->future : QFuture<T>(); }

    template <class F>
    Task then(QObject* context, F&& ok) const {
        m_s->ok = std::forward<F>(ok);
        arm(context);
        return *this;
    }
    template <class F>
    Task onFailed(QObject* context, F&& fail) const {
        m_s->fail = std::forward<F>(fail);
        arm(context);
        return *this;
    }

private:
    struct State {
        QFuture<T> future;
        Ok ok;
        Fail fail;
        bool armed = false;
    };

    static void complete(State& s) {
        std::optional<ApiError> error;
        [[maybe_unused]] std::conditional_t<std::is_void_v<T>, char, T> value{};
        try {
            s.future.waitForFinished();  // rethrows the producer's exception
            if (s.future.isCanceled()) throw ApiError(ApiError::Kind::Canceled, QObject::tr("Request canceled"));
            if constexpr (!std::is_void_v<T>) value = s.future.result();
        } catch (const ApiError& e) {
            error = e;
        } catch (...) {
            error = ApiError(ApiError::Kind::InvalidResponse, QObject::tr("Unexpected error"));
        }
        if (error) {
            if (s.fail) s.fail(*error);
        } else if (s.ok) {
            if constexpr (std::is_void_v<T>) s.ok();
            else s.ok(value);
        }
    }

    void arm(QObject* context) const {
        if (m_s->armed) return;
        m_s->armed = true;
        auto state = m_s;
        // Queued: handlers never run inside the call that registered them, and a context that is
        // already gone drops the registration.
        QMetaObject::invokeMethod(
            context,
            [state, context] {
                auto* watcher = new QFutureWatcher<T>(context);
                QObject::connect(watcher, &QFutureWatcher<T>::finished, context, [state, watcher] {
                    watcher->deleteLater();
                    complete(*state);
                });
                watcher->setFuture(state->future);
            },
            Qt::QueuedConnection);
    }

    std::shared_ptr<State> m_s;
};

template <class T>
QFuture<T> readyFuture(T value) {
    Deferred<T> d;
    d.resolve(std::move(value));
    return d.future();
}
inline QFuture<void> readyFuture() {
    Deferred<void> d;
    d.resolve();
    return d.future();
}
template <class T>
QFuture<T> failedFuture(const ApiError& error) {
    Deferred<T> d;
    d.reject(error);
    return d.future();
}

}  // namespace synapse
