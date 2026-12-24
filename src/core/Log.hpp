// src/core/Log.hpp

#pragma once

#include <QLoggingCategory>
#include <QString>
#include <qloggingcategory.h>

namespace astra::log {

// Logging categories. Use them with qCDebug / qCInfo / qCWarning / qCCritical, e.g.
//   qCWarning(log::lcHyprland) << "something happened";
Q_DECLARE_LOGGING_CATEGORY(lcApp)
Q_DECLARE_LOGGING_CATEGORY(lcCli)
Q_DECLARE_LOGGING_CATEGORY(lcIpc)
Q_DECLARE_LOGGING_CATEGORY(lcConfig)
Q_DECLARE_LOGGING_CATEGORY(lcHyprland)
Q_DECLARE_LOGGING_CATEGORY(lcLayerShell)
Q_DECLARE_LOGGING_CATEGORY(lcLauncher)
Q_DECLARE_LOGGING_CATEGORY(lcAudio)
Q_DECLARE_LOGGING_CATEGORY(lcBattery)
Q_DECLARE_LOGGING_CATEGORY(lcBrightness);
Q_DECLARE_LOGGING_CATEGORY(lcNetwork)
Q_DECLARE_LOGGING_CATEGORY(lcNotifications)

// Installs a Qt message handler that writes every message (qDebug, qWarning, QML console.log, Qt's
// own warnings, ...) to stderr and to the log file. Safe to call before QGuiApplication exists.
// Minimum level comes from ASTRA_LOG_LEVEL (debug, info, warning, critical). Default is info.
void init();

// Flushes and closes the log file. Messages after this only go to stderr.
void shutdown();

// Full path of the log file, or an empty string if it could not be opened.
QString filePath();

} // namespace astra::log
