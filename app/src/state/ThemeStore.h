// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QColor>
#include <QObject>
#include <QSettings>

namespace synapse {

/// User-editable colours and light/dark mode (persisted in QSettings).
class ThemeStore : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool dark READ isDark NOTIFY changed)
  Q_PROPERTY(QColor primary READ primary NOTIFY changed)
  Q_PROPERTY(QColor secondary READ secondary NOTIFY changed)
  Q_PROPERTY(QColor background READ background NOTIFY changed)
  Q_PROPERTY(QColor surface READ surface NOTIFY changed)
  Q_PROPERTY(QColor error READ error NOTIFY changed)
  Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
  Q_PROPERTY(QColor onPrimary READ onPrimary NOTIFY changed)
  Q_PROPERTY(QColor onSecondary READ onSecondary NOTIFY changed)
  Q_PROPERTY(QColor mutedForeground READ mutedForeground NOTIFY changed)
  Q_PROPERTY(QColor outgoingBubble READ outgoingBubble NOTIFY changed)
  Q_PROPERTY(QColor outgoingText READ outgoingText NOTIFY changed)
public:
  explicit ThemeStore(QObject *parent = nullptr);

  bool isDark() const { return m_dark; }
  QColor primary() const { return m_primary; }
  QColor secondary() const { return m_secondary; }
  QColor background() const { return m_background; }
  QColor surface() const { return m_surface; }
  QColor error() const { return m_error; }
  QColor foreground() const;
  QColor onPrimary() const;
  QColor onSecondary() const;
  QColor mutedForeground() const;
  QColor outgoingBubble() const;
  QColor outgoingText() const;

  Q_INVOKABLE void setDark(bool dark);
  /// key: primary | secondary | background | surface | error. `text`: #RRGGBB
  /// or #AARRGGBB.
  Q_INVOKABLE bool setColor(const QString &key, const QString &text);
  Q_INVOKABLE QString colorText(const QString &key) const;
  /// Resets the colours to the light or dark preset (and switches mode).
  Q_INVOKABLE void applyPreset(bool dark);
  Q_INVOKABLE void resetForDeletedAccount();

signals:
  void changed();

private:
  void load();
  void save() const;
  static QColor luminanceContrast(const QColor &c);

  bool m_dark = false;
  QColor m_primary, m_secondary, m_background, m_surface, m_error;
};

} // namespace synapse
