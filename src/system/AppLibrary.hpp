// src/system/AppLibrary.hpp

#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <qqmlintegration.h>
#include <qtypes.h>

namespace astra {

class AppLibrary : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit AppLibrary(QObject *parent = nullptr);

    // Rescan Application dirs
    Q_INVOKABLE void reload();
    // Search. Best Matches first, most used on top.
    [[nodiscard]] Q_INVOKABLE QVariantList search(const QString &query) const;
    // Start the app and record the use. Returns False if failed to start.
    Q_INVOKABLE bool launch(const QString &id);

private:
    struct App {
        QString id;
        QString file;
        QString name;
        QString genericName;
        QString comment;
        QString keywords;
        QString icon;
        QString exec;
        QString workingDir;
        bool terminal = false;
    };

    struct Usage {
        int count = 0;
        qint64 last = 0; // seconds since last epoch
    };

    void loadUsage();
    void saveUsage() const;
    [[nodiscard]] double frequency(const QString &id, qint64 now) const;
    [[nodiscard]] static int matchScore(const App &app, const QString &needle);

    QList<App> m_apps;
    QHash<QString, Usage> m_usage;
};

} // namespace astra
