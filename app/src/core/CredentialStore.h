// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include "Async.h"
#include <QByteArray>
#include <QFuture>
#include <QHash>
#include <QObject>
#include <QString>

namespace synapse {

/// Where the signed-in session is kept between runs.
class ICredentialStore : public QObject {
  Q_OBJECT
public:
  enum class Status { Ok, NotFound, Unavailable };
  struct ReadResult {
    Status status = Status::NotFound;
    QByteArray data;
  };

  using QObject::QObject;
  virtual Task<ReadResult> read(const QString &key) = 0;
  /// false: nothing could be stored (no secret service, access denied, ...).
  virtual Task<bool> write(const QString &key, const QByteArray &data) = 0;
  virtual Task<void> remove(const QString &key) = 0;
};

/// Never persists. Used when no secret service exists, and in tests.
class MemoryCredentialStore : public ICredentialStore {
  Q_OBJECT
public:
  explicit MemoryCredentialStore(bool persistent = true,
                                 QObject *parent = nullptr)
      : ICredentialStore(parent), m_persistent(persistent) {}
  Task<ReadResult> read(const QString &key) override;
  Task<bool> write(const QString &key, const QByteArray &data) override;
  Task<void> remove(const QString &key) override;

private:
  bool m_persistent; // false behaves like "no secret service available"
  QHash<QString, QByteArray> m_data;
};

/// libsecret / KWallet through QtKeychain. Compiled only when QtKeychain is
/// found.
ICredentialStore *createSystemCredentialStore(QObject *parent);

} // namespace synapse
