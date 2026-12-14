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
# Date/Time format, e.g. "ddd MMM d hh:mm
timeFormat = "ddd MMM d hh:mm"
)";

// Reads table[section][key] as a string into `out`.
// A missing key leaves `out` untouched (so it keeps its default). A key of the wrong type warns
// and also leaves `out` untouched. Returns true only if a string was read.
bool readStr(const toml::table &table, std::string_view section, std::string_view key, QString &out) {
    const auto node = table[section][key];

    if (const auto value = node.value<std::string>()) {
        out = QString::fromStdString(*value);
        return true;
    }

    if (node) {
        qCWarning(log::lcConfig) << QString::fromUtf8(section.data(), static_cast<qsizetype>(section.size())) +
                                        QLatin1Char('.') +
                                        QString::fromUtf8(key.data(), static_cast<qsizetype>(key.size()))
                                 << "must be a string - using default";
    }
    return false;
}

void readBarConfigs(const toml::table &table, Config::BarConfig &bar) {
    const Config::BarConfig defaults;

    if (readStr(table, "bar", "position", bar.position)) {
        bar.position = bar.position.trimmed().toLower();

        if (bar.position != "top" && bar.position != "bottom") {
            qCWarning(log::lcConfig) << R"(bar.position must be "top" or "bottom", got)" << bar.position
                                     << R"(- using "top")";
            bar.position = defaults.position;
        }
    }

    if (readStr(table, "bar", "timeFormat", bar.timeFormat) && bar.timeFormat.trimmed().isEmpty()) {
        qCWarning(log::lcConfig) << "bar.timeFormat must not be empty - using default";
        bar.timeFormat = defaults.timeFormat;
    }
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

    BarConfig bar;

    if (QFile::exists(m_path)) {
        try {
            const toml::table table = toml::parse_file(m_path.toStdString());

            readBarConfigs(table, bar);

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

    applyBar(bar);
}

// Swaps in the new values and emits a signal only for the fields that actually changed.
void Config::applyBar(const BarConfig &next) {
    if (next.position != m_bar.position) {
        m_bar.position = next.position;
        qCInfo(log::lcConfig) << "bar position is now" << m_bar.position;
        emit barPositionChanged();
    }

    if (next.timeFormat != m_bar.timeFormat) {
        m_bar.timeFormat = next.timeFormat;
        qCInfo(log::lcConfig) << "bar time format is now" << m_bar.timeFormat;
        emit barTimeFormatChanged();
    }
}

} // namespace astra
