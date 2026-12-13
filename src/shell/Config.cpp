// src/shell/Config.cpp

#include "shell/Config.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QtEnvironmentVariables>
#include <string>
#include <toml++/toml.hpp>

#include "core/Log.hpp"

namespace astra {

namespace {

constexpr auto kDefaultConfig = R"(# Astraeus configuration. Changes are applied while the shell is running.

[bar]
# "top" or "bottom"
position = "top"
)";

QString readBarConfigs(const toml::table &table) {
    QString position = QStringLiteral("top");

    if (const auto value = table["bar"]["position"].value<std::string>()) {
        const QString requested = QString::fromStdString(*value).trimmed().toLower();

        if (requested == "top" || requested == "bottom") {
            position = requested;
        } else {
            qCWarning(log::lcConfig) << R"(bar.position must be "top" or "bottom", got)" << requested
                                     << R"(- using "top")";
        }
    } else if (table["bar"]["position"]) {
        qCWarning(log::lcConfig) << "bar.position must be a string - using \"top\"";
    }

    return position;
}

} // namespace

Config::Config(QObject *parent) : QObject(parent), m_path(configPath()) {
    // Editors often save by writing a temp file and renaming it, which produces several events.
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(100);
    connect(&m_debounce, &QTimer::timeout, this, &Config::reload);

    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_debounce, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_debounce, qOverload<>(&QTimer::start));

    ensureDefaultFile();
    watchPaths();
    reload();
}

QString Config::configPath() {
    const QString configHome = qEnvironmentVariable("XDG_CONFIG_HOME");
    const QString base = configHome.isEmpty() ? QDir::homePath() + "/.config" : configHome;
    return base + "/astraeus/config.toml";
}

void Config::ensureDefaultFile() const {
    if (QFile::exists(m_path)) { return; }

    const QFileInfo info(m_path);
    if (!QDir().mkpath(info.absolutePath())) {
        qCWarning(log::lcConfig) << "cannot create config directory" << info.absolutePath();
        return;
    }

    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCWarning(log::lcConfig) << "cannot write default config" << m_path << ":" << file.errorString();
        return;
    }
    file.write(kDefaultConfig);
    if (!file.commit()) {
        qCWarning(log::lcConfig) << "cannot write default config" << m_path << ":" << file.errorString();
        return;
    }
    qCInfo(log::lcConfig) << "wrote default config to" << m_path;
}

// The file watch is dropped when the file is replaced, so this runs after every reload.
void Config::watchPaths() {
    const QString dir = QFileInfo(m_path).absolutePath();
    if (!m_watcher.directories().contains(dir) && QDir(dir).exists()) { m_watcher.addPath(dir); }
    if (!m_watcher.files().contains(m_path) && QFile::exists(m_path)) { m_watcher.addPath(m_path); }
}

void Config::reload() {
    watchPaths();

    QString position = QStringLiteral("top");

    if (QFile::exists(m_path)) {
        try {
            const toml::table table = toml::parse_file(m_path.toStdString());

            position = readBarConfigs(table);

        } catch (const toml::parse_error &error) {
            // Keep the current values rather than snapping back to defaults on a typo.
            qCWarning(log::lcConfig) << "failed to parse" << m_path << "at line" << error.source().begin.line
                                     << "column" << error.source().begin.column << ":"
                                     << QString::fromUtf8(error.description().data(),
                                                          static_cast<qsizetype>(error.description().size()));
            return;
        }
    } else {
        qCInfo(log::lcConfig) << "no config file at" << m_path << "- using defaults";
    }

    if (position != m_barPosition) {
        m_barPosition = position;
        qCInfo(log::lcConfig) << "bar position is now" << m_barPosition;
        emit barPositionChanged();
    }
}

} // namespace astra
