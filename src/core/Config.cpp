// src/core/Config.cpp

#include "core/Config.hpp"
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

[font]
# Font family used across Shell
family = "sans-serif"

[bar]
# "top" or "bottom"
position = "top"
# Date/Time format, e.g. "ddd MMM d hh:mm"
timeFormat = "ddd MMM d hh:mm"
)";

// A section that is present but is not a table (e.g. `font = "Inter"`) has no keys to read, so
// readStr() stays silent about it. Warn once for the whole section here.
void checkSection(const toml::table &table, std::string_view section, QStringList &warnings) {
    const auto node = table[section];

    if (node && !node.is_table()) {
        warnings << QString::fromUtf8(section.data(), static_cast<qsizetype>(section.size())) +
                        QStringLiteral(" must be a table, using defaults");
    }
}

// Reads table[section][key] as a string into `out`.
// A missing key leaves `out` untouched (so it keeps its default). A key of the wrong type adds a
// warning and also leaves `out` untouched. Returns true only if a string was read.
bool readStr(const toml::table &table, std::string_view section, std::string_view key, QString &out,
             QStringList &warnings) {
    const auto node = table[section][key];

    if (const auto value = node.value<std::string>()) {
        out = QString::fromStdString(*value);
        return true;
    }

    if (node) {
        warnings << QString::fromUtf8(section.data(), static_cast<qsizetype>(section.size())) + QLatin1Char('.') +
                        QString::fromUtf8(key.data(), static_cast<qsizetype>(key.size())) +
                        QStringLiteral(" must be a string, using default");
    }
    return false;
}

void readFontConfigs(const toml::table &table, Config::FontConfig &font, QStringList &warnings) {
    const Config::FontConfig defaults;
    checkSection(table, "font", warnings);

    if (readStr(table, "font", "family", font.family, warnings)) {
        font.family = font.family.trimmed();

        if (font.family.isEmpty()) {
            warnings << QStringLiteral("font.family must not be empty, using default");
            font.family = defaults.family;
        }
    }
}

void readBarConfigs(const toml::table &table, Config::BarConfig &bar, QStringList &warnings) {
    const Config::BarConfig defaults;
    checkSection(table, "bar", warnings);

    if (readStr(table, "bar", "position", bar.position, warnings)) {
        bar.position = bar.position.trimmed().toLower();

        if (bar.position != "top" && bar.position != "bottom") {
            warnings
                << QStringLiteral(R"(bar.position must be "top" or "bottom", got "%1", using "top")").arg(bar.position);
            bar.position = defaults.position;
        }
    }

    if (readStr(table, "bar", "timeFormat", bar.timeFormat, warnings) && bar.timeFormat.trimmed().isEmpty()) {
        warnings << QStringLiteral("bar.timeFormat must not be empty, using default");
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

Config::LoadResult Config::load(const QString &path) {
    LoadResult result;

    if (!QFile::exists(path)) {
        result.status = LoadStatus::Missing;
        return result;
    }

    try {
        const toml::table table = toml::parse_file(path.toStdString());
        readFontConfigs(table, result.font, result.warnings);
        readBarConfigs(table, result.bar, result.warnings);
    } catch (const toml::parse_error &error) {
        result.status = LoadStatus::ParseError;
        result.error = QStringLiteral("line %1, column %2: %3")
                           .arg(error.source().begin.line)
                           .arg(error.source().begin.column)
                           .arg(QString::fromUtf8(error.description().data(),
                                                  static_cast<qsizetype>(error.description().size())));
    }

    return result;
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

    const LoadResult result = load(m_path);

    for (const QString &warning : result.warnings) { qCWarning(log::lcConfig) << warning; }

    switch (result.status) {
        case LoadStatus::ParseError:
            // Keep the current values rather than snapping back to defaults on a typo.
            qCWarning(log::lcConfig) << "failed to parse" << m_path << "at" << result.error;
            return;
        case LoadStatus::Missing: qCInfo(log::lcConfig) << "no config file at" << m_path << "- using defaults"; break;
        case LoadStatus::Ok: break;
    }

    applyFont(result.font);
    applyBar(result.bar);
}

void Config::applyFont(const FontConfig &next) {
    if (next.family != m_font.family) {
        m_font.family = next.family;
        qCInfo(log::lcConfig) << "font family is now" << m_font.family;
        emit fontFamilyChanged();
    }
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
