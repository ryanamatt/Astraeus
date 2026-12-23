// src/system/Battery.hpp

#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>
#include <qqmlintegration.h>
#include <qtmetamacros.h>

namespace astra {

// System Battery chage, read from /sys/class/power_supply/
class Battery : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // false on Machines without a system battery
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY hasBatteryChanged)
    // 0 to 100, and 0 when there is no battery
    Q_PROPERTY(int percent READ percent NOTIFY percentChanged)

public:
    explicit Battery(QObject *parent = nullptr);

    [[nodiscard]] bool hasBattery() const { return m_hasBattery; }
    [[nodiscard]] int percent() const { return m_percent; }

    Q_INVOKABLE void refresh();

signals:
    void hasBatteryChanged();
    void percentChanged();

private:
    void detectBatteryDevice();
    void applyHasBattery(bool hasBattery);
    void applyPercent(int percent);

    bool m_hasBattery = false;
    ;
    int m_percent = 0;
    QString m_batteryPath; // e.g.g /sys/class/power_supply/
    QTimer m_pollTimer;
};

} // namespace astra
