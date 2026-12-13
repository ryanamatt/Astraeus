// src/shell/Audio.cpp

#include "shell/Audio.hpp"

#include <QRegularExpression>
#include <algorithm>

#include "core/Log.hpp"

namespace astra {

namespace {
constexpr auto kSink = "@DEFAULT_AUDIO_SINK@";
}

Audio::Audio(QObject *parent) : QObject(parent) {
    // Events come in bursts, coalesce them into one refresh.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Audio::refresh);

    m_restartTimer.setSingleShot(true);
    m_restartTimer.setInterval(2000);
    connect(&m_restartTimer, &QTimer::timeout, this, &Audio::startMonitor);

    connect(&m_monitor, &QProcess::readyReadStandardOutput, this, &Audio::handleMonitorData);
    connect(&m_monitor, &QProcess::finished, this, [this] {
        qCWarning(log::lcAudio) << "pactl subscribe exited, restarting in 2s";
        m_restartTimer.start();
    });
    connect(&m_monitor, &QProcess::errorOccurred, this, [](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            qCWarning(log::lcAudio) << "could not start pactl, volume will not follow external changes";
        }
    });

    // Sends the next queued volume once the previous wpctl call is done.
    connect(&m_setter, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus) {
        const QString err = QString::fromUtf8(m_setter.readAllStandardError()).trimmed();
        if (exitCode != 0) {
            qCWarning(log::lcAudio) << "wpctl set-volume failed, exit" << exitCode << "stderr" << err;
        } else {
            qCDebug(log::lcAudio) << "wpctl set-volume ok";
        }
        flushPending();
    });
    connect(&m_setter, &QProcess::errorOccurred, this, [](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) { qCWarning(log::lcAudio) << "could not start wpctl for set-volume"; }
    });

    startMonitor();
    refresh();
}

Audio::~Audio() {
    m_monitor.disconnect(this);
    m_monitor.kill();
    m_monitor.waitForFinished(500);
}

void Audio::startMonitor() {
    qCDebug(log::lcAudio) << "starting pactl subscribe";
    m_monitor.start("pactl", {"subscribe"});
}

void Audio::handleMonitorData() {
    const QByteArray data = m_monitor.readAllStandardOutput();
    // "Event 'change' on sink #52" or "Event 'change' on server #"
    // "on sink #" does not match "on sink-input #", so app streams are ignored.
    if (data.contains("on sink #") || data.contains("on server")) {
        qCDebug(log::lcAudio) << "pactl event" << data.trimmed();
        scheduleRefresh();
    }
}

void Audio::scheduleRefresh() {
    if (!m_refreshTimer.isActive()) { m_refreshTimer.start(); }
}

void Audio::refresh() {
    // While the user is dragging, our own value is newer than whatever wpctl would report.
    if (m_setter.state() != QProcess::NotRunning || m_pendingVolume) {
        qCDebug(log::lcAudio) << "refresh skipped, a volume change is in flight";
        return;
    }

    auto *proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc](int exitCode, QProcess::ExitStatus) {
        const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
        const QString err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
        proc->deleteLater();

        qCDebug(log::lcAudio) << "wpctl get-volume exit" << exitCode << "stdout" << out << "stderr" << err;

        // "Volume: 0.50" or "Volume: 0.50 [MUTED]"
        static const QRegularExpression re(R"(Volume:\s+([0-9.]+)(\s+\[MUTED\])?)");
        const auto match = re.match(out);
        if (!match.hasMatch()) {
            qCWarning(log::lcAudio) << "could not read the default sink volume";
            applyAvailable(false);
            return;
        }
        applyAvailable(true);
        applyVolume(std::clamp(match.captured(1).toDouble(), 0.0, 1.0));
        applyMuted(match.hasCaptured(2));
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) { return; }
        qCWarning(log::lcAudio) << "could not start wpctl";
        applyAvailable(false);
        proc->deleteLater();
    });
    proc->start("wpctl", {"get-volume", kSink});
}

void Audio::setVolume(double volume) {
    volume = std::clamp(volume, 0.0, 1.0);
    qCDebug(log::lcAudio) << "setVolume" << volume;
    applyVolume(volume); // optimistic, so the slider follows the mouse immediately
    m_pendingVolume = volume;
    flushPending();
}

void Audio::setMuted(bool muted) {
    qCDebug(log::lcAudio) << "setMuted" << muted;
    applyMuted(muted);

    auto *proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [proc](int exitCode, QProcess::ExitStatus) {
        const QString err = QString::fromUtf8(proc->readAllStandardError()).trimmed();
        if (exitCode != 0) {
            qCWarning(log::lcAudio) << "wpctl set-mute failed, exit" << exitCode << "stderr" << err;
        }
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, this, [proc](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) { return; }
        qCWarning(log::lcAudio) << "could not start wpctl for set-mute";
        proc->deleteLater();
    });
    proc->start("wpctl", {"set-mute", kSink, muted ? "1" : "0"});
}

void Audio::flushPending() {
    if (m_setter.state() != QProcess::NotRunning) { return; }

    if (m_pendingVolume) {
        const double volume = *m_pendingVolume;
        m_pendingVolume.reset();
        qCDebug(log::lcAudio) << "wpctl set-volume" << volume;
        m_setter.start("wpctl", {"set-volume", kSink, QString::number(volume, 'f', 2)});
        return;
    }
    scheduleRefresh();
}

void Audio::applyVolume(double volume) {
    if (qFuzzyCompare(volume + 1.0, m_volume + 1.0)) { return; }
    m_volume = volume;
    emit volumeChanged();
}

void Audio::applyMuted(bool muted) {
    if (muted == m_muted) { return; }
    m_muted = muted;
    emit mutedChanged();
}

void Audio::applyAvailable(bool available) {
    if (available == m_available) { return; }
    m_available = available;
    emit availableChanged();
}

} // namespace astra
