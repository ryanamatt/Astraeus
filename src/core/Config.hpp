// src/core/Config.hpp

#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <cstdint>

namespace astra {

// Loads ~/.config/astraeus/config.toml (or $XDG_CONFIG_HOME/astraeus/config.toml) and reloads it
// whenever it changes. A file that fails to parse keeps the previous values.
class Config : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Global font family, e.g. "sans-serif"
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY fontFamilyChanged)

    // "top" or "bottom"
    Q_PROPERTY(QString barPosition READ barPosition NOTIFY barPositionChanged)
    // A Qt date/time format string, e.g. "ddd MMM d hh:mm"
    Q_PROPERTY(QString barTimeFormat READ barTimeFormat NOTIFY barTimeFormatChanged)

public:
    explicit Config(QObject *parent = nullptr);

    struct BarConfig {
        QString position = QStringLiteral("top");
        QString timeFormat = QStringLiteral("ddd MMM d hh:mm");
    };

    struct FontConfig {
        QString family = QStringLiteral("sans-serif");
    };

    enum class LoadStatus : std::uint8_t { Ok, Missing, ParseError };

    struct LoadResult {
        LoadStatus status = LoadStatus::Ok;
        FontConfig font;      // Values read from the file, defaults for anything missing or rejected.
        BarConfig bar;        // Values read from the file, defaults for anything missing or rejected.
        QStringList warnings; // Values that were rejected and replaced by defaults.
        QString error;        // Set only when status is ParseError.
    };

    // Reads and validats the file at `path` without toching any Config instance and without logging.
    [[nodiscard]] static LoadResult load(const QString &path);

    [[nodiscard]] static QString configPath();
    [[nodiscard]] QString path() const { return m_path; }

    // Font Configs
    [[nodiscard]] QString fontFamily() const { return m_font.family; }

    // Bar Configs
    [[nodiscard]] QString barPosition() const { return m_bar.position; }
    [[nodiscard]] QString barTimeFormat() const { return m_bar.timeFormat; }

signals:
    void fontFamilyChanged();
    void barPositionChanged();
    void barTimeFormatChanged();

private:
    void ensureDefaultFile() const;
    void watchPaths();
    void reload();

    void applyFont(const FontConfig &next);
    void applyBar(const BarConfig &next);

    QString m_path;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;

    FontConfig m_font;
    BarConfig m_bar;
};

} // namespace astra
