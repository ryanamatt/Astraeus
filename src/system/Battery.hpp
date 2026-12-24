// src/system/Battery.hpp

#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQmlEngine>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <qcontainerfwd.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>
#include <vector>

namespace astra {

struct Peripheral {
    QString path;   // stable id: sysfs directory, or USB ids for a headset
    QString serial; // same for the cable and dongle of one device, when the driver reports it
    QString name;
    QString kind;     // "mouse", "keyboard" or "headset"
    int percent = -1; // -1 when the device did not answer
    bool charging = false;
    bool stale = false; // showing the last known value
};

// System Battery chage, read from /sys/class/power_supply/
class Battery : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // false on Machines without a system battery
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY hasBatteryChanged)
    // 0 to 100, and 0 when there is no battery
    Q_PROPERTY(int percent READ percent NOTIFY percentChanged)
    // true only while the battery is actually taking charge
    Q_PROPERTY(bool charging READ charging NOTIFY chargingChanged)
    // Every battery, system first: { name, kind, percent, charging, stale, icon, kindIcon }
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)

public:
    explicit Battery(QObject *parent = nullptr);
    ~Battery() override;

    [[nodiscard]] bool hasBattery() const { return m_hasBattery; }
    [[nodiscard]] int percent() const { return m_percent; }
    [[nodiscard]] bool charging() const { return m_charging; }
    [[nodiscard]] QVariantList devices() const { return m_devices; }

    Q_INVOKABLE void refresh();

signals:
    void hasBatteryChanged();
    void percentChanged();
    void chargingChanged();
    void devicesChanged();

private:
    void refreshSystem();
    void scanPeripherals();
    void applyPeripherals(std::vector<Peripheral> found);
    void queryHeadsets();
    void readHeadsetReply();
    void publishDevices();

    void detectBatteryDevice();
    void applyHasBattery(bool hasBattery);
    void applyPercent(int percent);
    void applyCharging(bool charging);

    bool m_hasBattery = false;
    int m_percent = 0;
    bool m_charging = false;
    QString m_batteryPath; // e.g.g /sys/class/power_supply/
    QTimer m_pollTimer;
    QTimer m_peripheralTimer;
    QPointer<QThread> m_scan;              // non-null while a peripheral scan is running
    std::vector<Peripheral> m_peripherals; // Razer
    std::vector<Peripheral> m_headsets;
    QTimer m_headsetTimer;
    QProcess m_headsetProcess;
    QVariantList m_devices;
};

} // namespace astra
