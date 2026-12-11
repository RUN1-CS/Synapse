#include "ThemeStore.h"

namespace synapse {

namespace {
struct Preset {
    const char* primary;
    const char* secondary;
    const char* background;
    const char* surface;
    const char* error;
};
constexpr Preset kLight{"#3f51b5", "#009688", "#f8f9ff", "#ffffff", "#f44336"};
constexpr Preset kDark{"#536dfe", "#64ffda", "#101114", "#1b1c20", "#ff5252"};
}  // namespace

ThemeStore::ThemeStore(QObject* parent) : QObject(parent) {
    load();
}

static QColor parseColor(const QString& text) {
    QString t = text.trimmed();
    if (!t.startsWith('#')) t.prepend('#');
    const int digits = t.size() - 1;
    if (digits != 6 && digits != 8) return {};
    const QColor c(t);  // QColor reads 8 digits as #AARRGGBB
    return c.isValid() ? c : QColor();
}

void ThemeStore::load() {
    QSettings s;
    m_dark = s.value(QStringLiteral("theme/dark"), false).toBool();
    const Preset& p = m_dark ? kDark : kLight;
    auto get = [&](const char* key, const char* fallback) {
        const QColor c = parseColor(s.value(QStringLiteral("theme/") + QLatin1String(key)).toString());
        return c.isValid() ? c : QColor(QLatin1String(fallback));
    };
    m_primary = get("primary", p.primary);
    m_secondary = get("secondary", p.secondary);
    m_background = get("background", p.background);
    m_surface = get("surface", p.surface);
    m_error = get("error", p.error);
}

void ThemeStore::save() const {
    QSettings s;
    s.setValue(QStringLiteral("theme/dark"), m_dark);
    s.setValue(QStringLiteral("theme/primary"), m_primary.name(QColor::HexArgb));
    s.setValue(QStringLiteral("theme/secondary"), m_secondary.name(QColor::HexArgb));
    s.setValue(QStringLiteral("theme/background"), m_background.name(QColor::HexArgb));
    s.setValue(QStringLiteral("theme/surface"), m_surface.name(QColor::HexArgb));
    s.setValue(QStringLiteral("theme/error"), m_error.name(QColor::HexArgb));
}

QColor ThemeStore::luminanceContrast(const QColor& c) {
    const double l = 0.299 * c.redF() + 0.587 * c.greenF() + 0.114 * c.blueF();
    return l > 0.55 ? QColor(QStringLiteral("#1b1b1f")) : QColor(QStringLiteral("#f2f2f6"));
}

QColor ThemeStore::foreground() const { return luminanceContrast(m_background); }
QColor ThemeStore::onPrimary() const { return luminanceContrast(m_primary); }
QColor ThemeStore::onSecondary() const { return luminanceContrast(m_secondary); }

QColor ThemeStore::mutedForeground() const {
    QColor c = foreground();
    c.setAlphaF(0.65);
    return c;
}

QColor ThemeStore::outgoingBubble() const {
    // primary blended into the surface: readable text on top in both modes
    const double t = m_dark ? 0.45 : 0.18;
    return QColor::fromRgbF(m_surface.redF() * (1 - t) + m_primary.redF() * t,
                            m_surface.greenF() * (1 - t) + m_primary.greenF() * t,
                            m_surface.blueF() * (1 - t) + m_primary.blueF() * t);
}

QColor ThemeStore::outgoingText() const { return luminanceContrast(outgoingBubble()); }

static bool matches(const QColor& c, const char* hex) { return c == QColor(QLatin1String(hex)); }

void ThemeStore::setDark(bool dark) {
    if (m_dark == dark) return;
    // Colours still at the other mode's defaults follow the switch. Customised colours stay.
    const Preset& old = m_dark ? kDark : kLight;
    const bool untouched = matches(m_primary, old.primary) && matches(m_secondary, old.secondary) &&
                           matches(m_background, old.background) && matches(m_surface, old.surface) &&
                           matches(m_error, old.error);
    if (untouched) {
        applyPreset(dark);
        return;
    }
    m_dark = dark;
    save();
    emit changed();
}

bool ThemeStore::setColor(const QString& key, const QString& text) {
    const QColor c = parseColor(text);
    if (!c.isValid()) return false;
    if (key == QLatin1String("primary")) m_primary = c;
    else if (key == QLatin1String("secondary")) m_secondary = c;
    else if (key == QLatin1String("background")) m_background = c;
    else if (key == QLatin1String("surface")) m_surface = c;
    else if (key == QLatin1String("error")) m_error = c;
    else return false;
    save();
    emit changed();
    return true;
}

QString ThemeStore::colorText(const QString& key) const {
    QColor c;
    if (key == QLatin1String("primary")) c = m_primary;
    else if (key == QLatin1String("secondary")) c = m_secondary;
    else if (key == QLatin1String("background")) c = m_background;
    else if (key == QLatin1String("surface")) c = m_surface;
    else if (key == QLatin1String("error")) c = m_error;
    return c.name(QColor::HexArgb);
}

void ThemeStore::applyPreset(bool dark) {
    const Preset& p = dark ? kDark : kLight;
    m_dark = dark;
    m_primary = QColor(QLatin1String(p.primary));
    m_secondary = QColor(QLatin1String(p.secondary));
    m_background = QColor(QLatin1String(p.background));
    m_surface = QColor(QLatin1String(p.surface));
    m_error = QColor(QLatin1String(p.error));
    save();
    emit changed();
}

void ThemeStore::resetForDeletedAccount() {
    QSettings().remove(QStringLiteral("theme"));
    load();
    emit changed();
}

}  // namespace synapse
