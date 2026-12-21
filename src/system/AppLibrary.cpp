// src/system/AppLibrary.cpp

#include "system/AppLibrary.hpp"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QVariantMap>
#include <algorithm>
#include <qcontainerfwd.h>
#include <qdiriterator.h>
#include <qjsonobject.h>
#include <qnamespace.h>
#include <qprocess.h>
#include <qregularexpression.h>
#include <qtypes.h>

#include "core/Log.hpp"

namespace astra {

namespace {

using Fields = QHash<QString, QString>;

QString usagePath() {
    QString dir = qEnvironmentVariable("XDG_STATE_HOME");
    if (dir.isEmpty()) { dir = QDir::homePath() + QStringLiteral("/.local/state"); }
    return dir + QStringLiteral("/astraeus/launcher.json");
}

QString unescape(const QString &value) {
    QString out;
    out.reserve(value.size());
    for (qsizetype i = 0; i < value.size(); ++i) {
        if (value[i] != u'\\' || i + 1 == value.size()) {
            out += value[i];
            continue;
        }
        const QChar next = value[++i];
        if (next == u's') {
            out += u' ';
        } else if (next == u'n') {
            out += u'\n';
        } else if (next == u't') {
            out += u'\t';
        } else if (next == u'r') {
            out += u'\r';
        } else if (next == u'\\') {
            out += u'\\';
        } else {
            out += u'\\';
            out += next;
        }
    }
    return out;
}

// Only the [Desktop Entry] group. QSettings is avoided because it mangles ';' and ','.
Fields readDesktopEntry(const QString &path) {
    Fields fields;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) { return fields; }

    bool inGroup = false;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith(u'[')) {
            inGroup = line == QStringLiteral("[Desktop Entry]");
            continue;
        }
        const qsizetype eq = line.indexOf(u'=');
        if (!inGroup || line.startsWith(u'#') || eq <= 0) { continue; }
        fields.insert(line.left(eq).trimmed(), unescape(line.mid(eq + 1).trimmed()));
    }
    return fields;
}

QString localized(const Fields &fields, const QString &key) {
    const QString locale = QLocale::system().name(); // e.g. "de_DE"
    for (const QString &tag : {locale, locale.section(u'_', 0, 0)}) {
        const auto it = fields.constFind(key + u'[' + tag + u']');
        if (it != fields.constEnd()) { return *it; }
    }
    return fields.value(key);
}

bool isVisible(const Fields &f) {
    if (f.value("Type") != u"Application" || f.value("Exec").isEmpty()) { return false; }
    if (f.value("NoDisplay") == u"true" || f.value("Hidden") == u"true") { return false; }

    const QString tryExec = f.value("TryExec");
    if (!tryExec.isEmpty() && QStandardPaths::findExecutable(tryExec).isEmpty()) { return false; }

    const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(u':', Qt::SkipEmptyParts);
    const auto listed = [&](const char *key) {
        const QStringList values = f.value(key).split(u';', Qt::SkipEmptyParts);
        return std::ranges::any_of(desktops, [&](const QString &d) { return values.contains(d); });
    };
    if (f.contains("OnlyShowIn") && !listed("OnlyShowIn")) { return false; }
    return !listed("NotShowIn");
}

// Splits an Exec line using the spec's double-quote rules.
QStringList tokenize(const QString &exec) {
    QStringList args;
    QString current;
    bool quoted = false;
    bool started = false;
    for (qsizetype i = 0; i < exec.size(); ++i) {
        const QChar c = exec[i];
        if (c == u'"') {
            quoted = !quoted;
            started = true;
        } else if (quoted && c == u'\\' && i + 1 < exec.size()) {
            current += exec[++i];
        } else if (!quoted && c.isSpace()) {
            if (started) { args << current; }
            current.clear();
            started = false;
        } else {
            current += c;
            started = true;
        }
    }
    if (started) { args << current; }
    return args;
}

// Fills in the field codes. We never pass files or URLs, so those are dropped.
QStringList expandExec(const QString &exec, const QString &name, const QString &icon, const QString &file) {
    QStringList out;
    for (const QString &arg : tokenize(exec)) {
        if (arg == u"%i") {
            if (!icon.isEmpty()) { out << QStringLiteral("--icon") << icon; }
            continue;
        }
        QString expanded;
        bool hadCode = false;
        for (qsizetype i = 0; i < arg.size(); ++i) {
            if (arg[i] != u'%' || i + 1 == arg.size()) {
                expanded += arg[i];
                continue;
            }
            hadCode = true;
            const QChar code = arg[++i];
            if (code == u'%') {
                expanded += u'%';
            } else if (code == u'c') {
                expanded += name;
            } else if (code == u'k') {
                expanded += file;
            }
        }
        if (!hadCode || !expanded.isEmpty()) { out << expanded; }
    }
    return out;
}

// Command prefix used for Terminal=true entries.
QStringList terminalPrefix() {
    const QStringList candidates{
        qEnvironmentVariable("TERMINAL"),
        "xdg-terminal-exec",
        "kitty",
        "alacritty",
        "foot",
        "ghostty",
        "wezterm",
        "konsole",
        "xterm",
    };
    for (const QString &name : candidates) {
        if (name.isEmpty() || QStandardPaths::findExecutable(name).isEmpty()) { continue; }
        if (name == u"xdg-terminal-exec") { return {name}; }
        return {name, QStringLiteral("-e")};
    }
    return {};
}

} // namespace

AppLibrary::AppLibrary(QObject *parent) : QObject(parent) {
    loadUsage();
    reload();
}

void AppLibrary::reload() {
    m_apps.clear();
    QSet<QString> seen;

    // Ordered by priotrit, so a file in ~/.local/share overrides the system one.
    const QStringList roots = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &root : roots) {
        QDirIterator it(root, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            const QString id = QDir(root).relativeFilePath(path).replace(u'/', u'-');
            if (seen.contains(id)) { continue; }
            seen.insert(id); // hidden entries still mask lower priority ones

            const Fields f = readDesktopEntry(path);
            if (!isVisible(f)) { continue; }
            const QString name = localized(f, "Name");
            if (name.isEmpty()) { continue; }

            m_apps.append({
                .id = id,
                .file = path,
                .name = name,
                .genericName = localized(f, "GenericName"),
                .comment = localized(f, "Comment"),
                .keywords = localized(f, "Keywords"),
                .icon = localized(f, "Icon"),
                .exec = f.value("Exec"),
                .workingDir = f.value("Path"),
                .terminal = f.value("Terminal") == u"true",
            });
        }
    }
}

// 0 means no match, higher is better.
int AppLibrary::matchScore(const App &app, const QString &needle) {
    if (needle.isEmpty()) { return 1; }
    const QString name = app.name.toCaseFolded();
    if (name.startsWith(needle)) { return 5; }

    static const QRegularExpression seperators(QStringLiteral(R"([\s\-_.]+)"));
    const QStringList words = name.split(seperators, Qt::SkipEmptyParts);
    if (std::ranges::any_of(words, [&](const QString &w) { return w.startsWith(needle); })) { return 4; }

    const QString extra = app.genericName + u' ' + app.keywords + u' ' + app.comment;
    if (extra.contains(needle, Qt::CaseInsensitive)) { return 2; }

    // Fuzzy: the typer letters appear in order, e.g. "ffx" finds firefox.
    qsizetype pos = 0;
    for (const QChar c : needle) {
        pos = name.indexOf(c, pos);
        if (pos < 0) { return 0; }
        ++pos;
    }
    return 1;
}

// Use Count, weighting by how long ago the last launch was.
double AppLibrary::frequency(const QString &id, qint64 now) const {
    const Usage usage = m_usage.value(id);
    if (usage.count == 0) { return 0; }
    const qint64 days = (now - usage.last) / 86400;
    const double weight = [&] {
        if (days < 1) { return 4.0; }
        if (days < 7) { return 2.0; }
        if (days < 30) { return 1.0; }
        return 0.25;
    }();
    return usage.count * weight;
}

QVariantList AppLibrary::search(const QString &query) const {
    struct Hit {
        const App *app;
        int score;
        double frequency;
    };

    const QString needle = query.trimmed().toCaseFolded();
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QList<Hit> hits;
    for (const App &app : m_apps) {
        const int score = matchScore(app, needle);
        if (score > 0) { hits.append({.app = &app, .score = score, .frequency = frequency(app.id, now)}); }
    }

    // Match equality first.
    std::ranges::sort(hits, [](const Hit &a, const Hit &b) {
        if (a.score != b.score) { return a.score > b.score; }
        if (a.frequency != b.frequency) { return a.frequency > b.frequency; }
        return QString::localeAwareCompare(a.app->name, b.app->name) < 0;
    });

    QVariantList list;
    list.reserve(hits.size());
    for (const Hit &hit : std::as_const(hits)) {
        const App &app = *hit.app;
        list.append(QVariantMap{
            {"id", app.id},
            {"name", app.name},
            {"description", app.genericName.isEmpty() ? app.comment : app.genericName},
            {"icon", app.icon},
        });
    }

    return list;
}

bool AppLibrary::launch(const QString &id) {
    const auto app = std::ranges::find(m_apps, id, &App::id);
    if (app == m_apps.end()) { return false; }

    QStringList args = expandExec(app->exec, app->name, app->icon, app->file);
    if (args.isEmpty()) { return false; }
    if (app->terminal) {
        const QStringList prefix = terminalPrefix();
        if (prefix.isEmpty()) {
            qCWarning(log::lcLauncher) << "launcher: no terminal found, set $TERMINAL";
            return false;
        }
        args = prefix + args;
    }

    QProcess process;
    process.setProgram(args.takeFirst());
    process.setArguments(args);
    process.setWorkingDirectory(app->workingDir.isEmpty() ? QDir::homePath() : app->workingDir);

    // The shell may have this set for itself. Inherited, it would turn Qt apps into layer surfaces.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("QT_WAYLAND_SHELL_INTEGRATION"));
    process.setProcessEnvironment(env);
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());

    if (!process.startDetached()) {
        qCWarning(log::lcLauncher) << "launcher: could not start" << id << process.errorString();
        return false;
    }

    Usage &usage = m_usage[id];
    ++usage.count;
    usage.last = QDateTime::currentSecsSinceEpoch();
    saveUsage();
    return true;
}

void AppLibrary::loadUsage() {
    QFile file(usagePath());
    if (!file.open(QIODevice::ReadOnly)) { return; }
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        m_usage.insert(it.key(), {.count = entry.value("count").toInt(), .last = entry.value("last").toInteger()});
    }
}

void AppLibrary::saveUsage() const {
    const QString path = usagePath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    QJsonObject root;
    for (auto it = m_usage.begin(); it != m_usage.end(); ++it) {
        root.insert(it.key(), QJsonObject{{"count", it->count}, {"last", it->last}});
    }

    // Written atomically, so a crash cannot leave half a file behind.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson()) < 0 || !file.commit()) {
        qCWarning(log::lcLauncher) << "launcher: could not save" << path;
    }
}

} // namespace astra
