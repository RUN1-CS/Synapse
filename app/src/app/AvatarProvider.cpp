// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "AvatarProvider.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QQuickTextureFactory>
#include <QUrl>

namespace synapse {

namespace {

class Response : public QQuickImageResponse {
public:
  Response(QNetworkAccessManager *nam, int size, const QColor &color,
           const QString &initial, const QUrl &url)
      : m_size(size), m_color(color), m_initial(initial) {
    if (!url.isValid() || url.isEmpty() || nam == nullptr) {
      finishWithPlaceholder();
      return;
    }
    QNetworkRequest req(url);
    req.setAttribute(
        QNetworkRequest::CacheLoadControlAttribute,
        QNetworkRequest::PreferCache); // file names are unique per upload
    req.setTransferTimeout(15000);
    m_reply = nam->get(req);
    connect(m_reply, &QNetworkReply::finished, this, [this] {
      QImage img;
      if (m_reply->error() == QNetworkReply::NoError)
        img.loadFromData(m_reply->readAll());
      m_reply->deleteLater();
      m_reply = nullptr;
      if (img.isNull())
        finishWithPlaceholder();
      else {
        m_image = AvatarProvider::rounded(img, m_size);
        emit finished();
      }
    });
  }

  QQuickTextureFactory *textureFactory() const override {
    return QQuickTextureFactory::textureFactoryForImage(m_image);
  }

  void cancel() override {
    if (m_reply)
      m_reply->abort();
  }

private:
  void finishWithPlaceholder() {
    m_image = AvatarProvider::placeholder(m_size, m_color, m_initial);
    QMetaObject::invokeMethod(this, &QQuickImageResponse::finished,
                              Qt::QueuedConnection);
  }

  int m_size;
  QColor m_color;
  QString m_initial;
  QNetworkReply *m_reply = nullptr;
  QImage m_image;
};

} // namespace

QImage AvatarProvider::placeholder(int size, const QColor &color,
                                   const QString &initial) {
  QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
  img.fill(Qt::transparent);
  QPainter p(&img);
  p.setRenderHint(QPainter::Antialiasing);
  p.setBrush(color);
  p.setPen(Qt::NoPen);
  p.drawEllipse(img.rect());
  QFont f = p.font();
  f.setPixelSize(qMax(8, size * 45 / 100));
  f.setBold(true);
  p.setFont(f);
  const double lum =
      0.299 * color.redF() + 0.587 * color.greenF() + 0.114 * color.blueF();
  p.setPen(lum > 0.6 ? QColor(0x1b, 0x1b, 0x1f) : Qt::white);
  p.drawText(img.rect(), Qt::AlignCenter, initial.left(1));
  return img;
}

QImage AvatarProvider::rounded(const QImage &source, int size) {
  QImage out(size, size, QImage::Format_ARGB32_Premultiplied);
  out.fill(Qt::transparent);
  QPainter p(&out);
  p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
  QPainterPath clip;
  clip.addEllipse(QRectF(0, 0, size, size));
  p.setClipPath(clip);
  const QImage scaled = source.scaled(
      size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
  p.drawImage((size - scaled.width()) / 2, (size - scaled.height()) / 2,
              scaled);
  return out;
}

QQuickImageResponse *AvatarProvider::requestImageResponse(const QString &id,
                                                          const QSize &) {
  const QStringList parts = id.split('/');
  const int size = parts.value(0).toInt() > 0 ? parts.value(0).toInt() * 2
                                              : 128; // 2x for HiDPI
  const QColor color(QStringLiteral("#") + parts.value(1));
  const QString initial = QUrl::fromPercentEncoding(parts.value(2).toUtf8());
  const QUrl url(QUrl::fromPercentEncoding(parts.mid(3).join('/').toUtf8()));
  return new Response(
      m_nam, size, color.isValid() ? color : QColor(QStringLiteral("#3f51b5")),
      initial, url);
}

} // namespace synapse
