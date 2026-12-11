// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QEventLoop>
#include <QFutureWatcher>
#include <QTimer>
#include <QtTest>

#include "core/Async.h"

namespace synapse::test {

/// Spin the event loop until `f` finishes; QFAIL on timeout. Rethrows the
/// future's exception.
template <class T> T await(QFuture<T> f, int timeoutMs = 10000) {
  QFutureWatcher<T> w;
  QEventLoop loop;
  QObject::connect(&w, &QFutureWatcher<T>::finished, &loop, &QEventLoop::quit);
  QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
  w.setFuture(f);
  if (!f.isFinished())
    loop.exec();
  if (!f.isFinished())
    QTest::qFail("future did not finish in time", __FILE__, __LINE__);
  return f.result();
}

inline void await(QFuture<void> f, int timeoutMs = 10000) {
  QFutureWatcher<void> w;
  QEventLoop loop;
  QObject::connect(&w, &QFutureWatcher<void>::finished, &loop,
                   &QEventLoop::quit);
  QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
  w.setFuture(f);
  if (!f.isFinished())
    loop.exec();
  if (!f.isFinished())
    QTest::qFail("future did not finish in time", __FILE__, __LINE__);
  f.waitForFinished(); // rethrows
}

/// The ApiError a failing future carries (QFAIL if it succeeds).
template <class T> ApiError awaitError(QFuture<T> f, int timeoutMs = 10000) {
  try {
    await(f, timeoutMs);
  } catch (const ApiError &e) {
    return e;
  }
  QTest::qFail("expected the future to fail", __FILE__, __LINE__);
  return {};
}

// Task<T> flavours of the helpers above.
template <class T> T await(Task<T> t, int timeoutMs = 10000) {
  return await(t.future(), timeoutMs);
}
inline void await(Task<void> t, int timeoutMs = 10000) {
  await(t.future(), timeoutMs);
}
template <class T> ApiError awaitError(Task<T> t, int timeoutMs = 10000) {
  return awaitError(t.future(), timeoutMs);
}

/// Pump events for `ms`.
inline void pump(int ms) {
  QEventLoop loop;
  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}

} // namespace synapse::test
