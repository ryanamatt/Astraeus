// src/system/Battery.cpp

#include "system/Battery.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <memory>
#include <qloggingcategory.h>
#include <qobject.h>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "core/Log.hpp"

namespace astra {

namespace {

constexpr const char *kPowerSupplyRoot = "/sys/class/power_supply";
// sysfs does not reliably raise inotify events, so poll. Kept short so plugging in shows up quickly.
constexpr int kPollMs = 3'000;
constexpr const char *kHidDriverRoot = "/sys/bus/hid/drivers";
// Each peripheral read is a USB exchange with the device, so poll these less often.
constexpr int kPeripheralPollMs = 15'000;
// HeadsetControl starts a process and talks to the headset, so poll it least often.
constexpr int kHeadsetPollMs = 30'000;

bool readIntFile(const std::filesystem::path &path, int *outValue) {
    std::ifstream file(path);
    int value = 0;
    if (!(file >> value)) { return false; }
    *outValue = value;
    return true;
}

std::string readWordFile(const std::filesystem::path &path) {
    std::ifstream file(path);
    std::string word;
    file >> word;
    return word;
}

std::string readLineFile(const std::filesystem::path &path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file, line);
    return line;
}

// power_supply also lists AC adapters and the batteries of mice, headsets, so on.
bool isSystemBattery(const std::filesystem::path &device) {
    if (readWordFile(device / "type") != "Battery") { return false; }
    if (readWordFile(device / "scope") == "Device") { return false; }
    int present = 1;
    readIntFile(device / "present", &present);
    int capacity = 0;
    return present != 0 && readIntFile(device / "capacity", &capacity);
}

// Runs on a worker thread: reads can block while a wireless device wakes up.
std::vector<Peripheral> readRazerPeripherals() {
    constexpr auto kDrivers = std::to_array<std::pair<const char *, const char *>>({
        {"razermouse", "mouse"},
        {"razerkbd", "keyboard"},
    });

    std::vector<Peripheral> found;
    for (const auto &[driver, kind] : kDrivers) {
        std::error_code error;
        const auto root = std::filesystem::path(kHidDriverRoot) / driver;
        for (std::filesystem::directory_iterator it(root, error), end; !error && it != end; it.increment(error)) {
            const auto device = it->path();
            // The driver only creates charge_level for models that have a battery.
            std::error_code missing;
            if (!std::filesystem::exists(device / "charge_level", missing)) { continue; }

            Peripheral p;
            p.path = QString::fromStdString(device.string());
            p.kind = QString::fromLatin1(kind);
            p.name = QString::fromStdString(readLineFile(device / "device_type")).trimmed();
            p.serial = QString::fromStdString(readLineFile(device / "device_serial")).trimmed();

            int status = 0;
            readIntFile(device / "charge_status", &status);
            p.charging = status == 1;

            int raw = 0;
            // 0 while not charging means a sleeping or switched off device, not an empty one.
            if (readIntFile(device / "charge_level", &raw) && (raw > 0 || p.charging)) {
                p.percent = ((std::clamp(raw, 0, 255) * 100) + 127) / 255;
            }
            found.push_back(std::move(p));
        }
    }
    std::ranges::sort(found, {}, &Peripheral::path);
    return found;
}

QString levelIcon(int percent, bool charging) {
    using namespace Qt::Literals::StringLiterals;
    const QStringView level = [&] {
        if (percent <= 10) { return u"battery-caution"_sv; }
        if (percent <= 30) { return u"battery-low"_sv; }
        if (percent <= 80) { return u"battery-good"_sv; }
        return u"battery-full"_sv;
    }();

    return charging ? level + u"-charging"_s : level.toString();
}

// A device that is still connected but did not answer keeps its last reading.
void keepLastReadings(std::vector<Peripheral> &found, const std::vector<Peripheral> &previous) {
    for (Peripheral &p : found) {
        if (p.percent >= 0) { continue; }
        const auto old = std::ranges::find(previous, p.path, &Peripheral::path);
        if (old == previous.end() || old->percent < 0) { continue; }
        p.percent = old->percent;
        p.stale = true;
        if (p.serial.isEmpty()) { p.serial = old->serial; }
        if (p.name.isEmpty()) { p.name = old->name; }
    }
}

QString kindIcon(const QString &kind) {
    if (kind == "mouse") { return "input-mouse"; }
    if (kind == "keyboard") { return "input-keyboard"; }
    if (kind == "headset") { return "audio-headset"; }
    return "computer-laptop";
}

QVariantMap deviceEntry(const QString &name, const QString &kind, int percent, bool charging, bool stale) {
    return {
        {"name", name},
        {"kind", kind},
        {"percent", percent},
        {"charging", charging},
        {"stale", stale},
        {"icon", levelIcon(percent, charging)},
        {"kindIcon", kindIcon(kind)},
    };
}

} // namespace

Battery::Battery(QObject *parent) : QObject(parent) {
    m_pollTimer.setInterval(kPollMs);
    connect(&m_pollTimer, &QTimer::timeout, this, &Battery::refreshSystem);
    m_pollTimer.start();

    m_peripheralTimer.setInterval(kPeripheralPollMs);
    connect(&m_peripheralTimer, &QTimer::timeout, this, &Battery::scanPeripherals);
    m_peripheralTimer.start();

    m_headsetTimer.setInterval(kHeadsetPollMs);
    connect(&m_headsetTimer, &QTimer::timeout, this, &Battery::queryHeadsets);
    m_headsetTimer.start();

    connect(&m_headsetProcess, &QProcess::finished, this, &Battery::readHeadsetReply);
    connect(&m_headsetProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) { qCDebug(log::lcBattery) << "headsetcontrol is not installed"; }
    });

    refresh();
}

Battery::~Battery() {
    m_headsetProcess.disconnect(this);
    if (m_headsetProcess.state() != QProcess::NotRunning) {
        m_headsetProcess.kill();
        m_headsetProcess.waitForFinished(500);
    }
    if (m_scan) {
        m_scan->wait();
        delete m_scan;
    }
}

void Battery::detectBatteryDevice() {
    m_batteryPath.clear();

    // The error_code overloads keep a missing or unreadble sysfs from throwing.
    std::error_code error;
    std::vector<std::filesystem::path> batteries;
    for (std::filesystem::directory_iterator it(kPowerSupplyRoot, error), end; !error && it != end;
         it.increment(error)) {
        if (isSystemBattery(it->path())) { batteries.push_back(it->path()); }
    }
    if (batteries.empty()) { return; }

    // Directoy order is unspecified, so sort to always picks BAT0 before BAT1
    std::ranges::sort(batteries);
    m_batteryPath = QString::fromStdString(batteries.front().string());
    qCDebug(log::lcBattery) << "using battery" << m_batteryPath;
}

void Battery::refresh() {
    refreshSystem();
    scanPeripherals();
    queryHeadsets();
}

void Battery::queryHeadsets() {
    if (m_headsetProcess.state() != QProcess::NotRunning) {
        m_headsetProcess.kill(); // hung for a whole interval, try again next time
        return;
    }
    m_headsetProcess.start("headsetcontrol", {"--battery", "--output", "json"});
}

void Battery::readHeadsetReply() {
    const QJsonDocument reply = QJsonDocument::fromJson(m_headsetProcess.readAllStandardOutput());
    if (!reply.isObject()) { return; } // crashed or killed: keep what we had

    std::vector<Peripheral> found;
    for (const auto &value : reply.object().value("devices").toArray()) {
        const QJsonObject device = value.toObject();
        const QJsonObject battery = device.value("battery").toObject();
        if (battery.isEmpty()) { continue; } // wired headset, no battery

        Peripheral p;
        p.path = device.value("id_vendor").toString() + ":" + device.value("id_product").toString();
        p.kind = "headset";
        p.name = device.value("device").toString();
        const QString status = battery.value("status").toString();
        p.charging = status == "BATTERY_CHARGING";
        // Anything else is BATTERY_UNAVAILABLE: the headset is off or out of range.
        if (p.charging || status == "BATTERY_AVAILABLE") {
            p.percent = std::clamp(battery.value("level").toInt(-1), -1, 100);
        }
        found.push_back(std::move(p));
    }
    keepLastReadings(found, m_headsets);
    m_headsets = std::move(found);
    publishDevices();
}

void Battery::scanPeripherals() {
    if (m_scan) { return; } // prev scan has not finished

    auto result = std::make_shared<std::vector<Peripheral>>();
    QThread *thread = QThread::create([result] { *result = readRazerPeripherals(); });
    m_scan = thread;
    connect(thread, &QThread::finished, this, [this, thread, result] {
        m_scan.clear();
        thread->deleteLater();
        applyPeripherals(std::move(*result));
    });
    thread->start();
}

void Battery::applyPeripherals(std::vector<Peripheral> found) {
    keepLastReadings(found, m_peripherals);
    m_peripherals = std::move(found);
    publishDevices();
}

void Battery::publishDevices() {
    // A device on its cable with the dongle still plugged in shows up twice. Keep the better reading.
    const auto score = [](const Peripheral &p) { return (p.stale ? 0 : 2) + (p.charging ? 1 : 0); };
    std::vector<Peripheral> unique;
    for (const Peripheral &p : m_peripherals) {
        if (p.percent < 0) { continue; }
        const auto same = std::ranges::find_if(
            unique, [&p](const Peripheral &u) { return !p.serial.isEmpty() && u.serial == p.serial; });
        if (same == unique.end()) {
            unique.push_back(p);
        } else if (score(p) > score(*same)) {
            *same = p;
        }
    }

    QVariantList devices;
    if (m_hasBattery) { devices.append(deviceEntry("System", "system", m_percent, m_charging, false)); }
    for (const Peripheral &p : unique) {
        const QString name = p.name.isEmpty() ? "Razer " + p.kind : p.name;
        devices.append(deviceEntry(name, p.kind, p.percent, p.charging, p.stale));
    }
    for (const Peripheral &p : m_headsets) {
        if (p.percent < 0) { continue; }
        devices.append(deviceEntry(p.name, p.kind, p.percent, p.charging, p.stale));
    }

    if (devices == m_devices) { return; }
    m_devices = devices;
    emit devicesChanged();
}

void Battery::refreshSystem() {
    if (m_batteryPath.isEmpty()) { detectBatteryDevice(); }

    int capacity = 0;
    const bool ok = !m_batteryPath.isEmpty() &&
                    readIntFile(std::filesystem::path(m_batteryPath.toStdString()) / "capacity", &capacity);
    if (!ok) {
        if (m_hasBattery) { qCWarning(log::lcBattery) << "lost the battery at" << m_batteryPath; }
        m_batteryPath.clear(); // detect again at next poll
        applyPercent(0);
        applyCharging(false);
        applyHasBattery(false);
        publishDevices();
        return;
    }

    applyPercent(std::clamp(capacity, 0, 100));
    // Other values are Discharging, Full, Not charging and Unknown.
    applyCharging(readWordFile(std::filesystem::path(m_batteryPath.toStdString()) / "status") == "Charging");
    applyHasBattery(true);
    publishDevices();
}

void Battery::applyHasBattery(bool hasBattery) {
    if (hasBattery == m_hasBattery) { return; }
    m_hasBattery = hasBattery;
    emit hasBatteryChanged();
}

void Battery::applyPercent(int percent) {
    if (percent == m_percent) { return; }
    m_percent = percent;
    emit percentChanged();
}

void Battery::applyCharging(bool charging) {
    if (charging == m_charging) { return; }
    m_charging = charging;
    emit chargingChanged();
}

} // namespace astra
