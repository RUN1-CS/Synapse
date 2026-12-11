// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QDateTime>
#include <QLocale>

namespace synapse {

/// "14:05" today, "Mon 3 Nov" within the week, otherwise the short date.
inline QString formatTimestamp(const QDateTime &dt) {
  if (!dt.isValid())
    return {};
  const QLocale loc;
  const QDate today = QDate::currentDate();
  if (dt.date() == today)
    return loc.toString(dt.time(), QLocale::ShortFormat);
  if (dt.date().daysTo(today) < 7 && dt.date() <= today)
    return loc.toString(dt, QStringLiteral("ddd HH:mm"));
  return loc.toString(dt.date(), QLocale::ShortFormat);
}

} // namespace synapse
