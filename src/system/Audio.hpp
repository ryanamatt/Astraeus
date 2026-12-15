// src/system/Audio.hpp

#pragma once

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <optional>
#include <qqmlintegration.h>

namespace astra {

// Default audio output, via WirePlumber / PipeWire.
//   wpctl            read and set volume and mute
//   pactl subscribe  change notifications (served by pipewire-pulse)
class Audio : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // 0.0 to 1.0 (values above 1.0 are clamped for the UI)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    // False when wpctl is missing or there is no default sink.
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    explicit Audio(QObject *parent = nullptr);
    ~Audio() override;

    [[nodiscard]] double volume() const { return m_volume; }
    [[nodiscard]] bool muted() const { return m_muted; }
    [[nodiscard]] bool available() const { return m_available; }

    Q_INVOKABLE void setVolume(double volume);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void toggleMute() { setMuted(!m_muted); }

signals:
    void volumeChanged();
    void mutedChanged();
    void availableChanged();

private:
    void startMonitor();
    void handleMonitorData();
    void scheduleRefresh();
    void refresh();
    void flushPending();

    void applyVolume(double volume);
    void applyMuted(bool muted);
    void applyAvailable(bool available);

    double m_volume = 0.0;
    bool m_muted = false;
    bool m_available = false;

    QProcess m_monitor;
    QProcess m_setter;
    std::optional<double> m_pendingVolume;
    QTimer m_refreshTimer;
    QTimer m_restartTimer;
};

} // namespace astra
