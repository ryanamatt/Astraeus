// src/shell/Config.hpp

#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

namespace astra {

// Loads ~/.config/astraeus/config.toml (or $XDG_CONFIG_HOME/astraeus/config.toml) and reloads it
// whenever it changes. A file that fails to parse keeps the previous values.
class Config : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // "top" or "bottom"
    Q_PROPERTY(QString barPosition READ barPosition NOTIFY barPositionChanged)

public:
    explicit Config(QObject *parent = nullptr);

    [[nodiscard]] QString barPosition() const { return m_barPosition; }
    [[nodiscard]] QString path() const { return m_path; }

signals:
    void barPositionChanged();

private:
    static QString configPath();
    void ensureDefaultFile() const;
    void watchPaths();
    void reload();

    QString m_path;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;

    QString m_barPosition = QStringLiteral("top");
};

} // namespace astra
