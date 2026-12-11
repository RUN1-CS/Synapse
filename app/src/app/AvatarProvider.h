// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QQuickAsyncImageProvider>

class QNetworkAccessManager;

namespace synapse {

/// image://avatar/<size>/<rrggbb>/<initial>/<percent-encoded url>
/// Returns a round image: the downloaded picture (cached on disk), or a
/// coloured disc with the user's initial when there is no picture or it cannot
/// be loaded.
class AvatarProvider : public QQuickAsyncImageProvider {
public:
  explicit AvatarProvider(QNetworkAccessManager *nam) : m_nam(nam) {}
  QQuickImageResponse *
  requestImageResponse(const QString &id, const QSize &requestedSize) override;

  static QImage placeholder(int size, const QColor &color,
                            const QString &initial);
  static QImage rounded(const QImage &source, int size);

private:
  QNetworkAccessManager *m_nam;
};

} // namespace synapse
