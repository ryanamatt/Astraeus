// src/system/Battery.cpp

#include "system/Battery.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <qloggingcategory.h>
#include <qobject.h>
#include <string>
#include <system_error>
#include <vector>

#include "core/Log.hpp"

namespace astra {

namespace {

constexpr const char *kPowerSupplyRoot = "/sys/class/power_supply";
// sysfs does not reliably raise inotify events, so poll. Kept short so plugging in shows up quickly.
constexpr int kPollMs = 3'000;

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

// power_supply also lists AC adapters and the batteries of mice, headsets, so on.
bool isSystemBattery(const std::filesystem::path &device) {
    if (readWordFile(device / "type") != "Battery") { return false; }
    if (readWordFile(device / "scope") == "Device") { return false; }
    int present = 1;
    readIntFile(device / "present", &present);
    int capacity = 0;
    return present != 0 && readIntFile(device / "capacity", &capacity);
}

} // namespace

Battery::Battery(QObject *parent) : QObject(parent) {
    m_pollTimer.setInterval(kPollMs);
    connect(&m_pollTimer, &QTimer::timeout, this, &Battery::refresh);
    m_pollTimer.start();

    refresh();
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
    std::sort(batteries.begin(), batteries.end());
    m_batteryPath = QString::fromStdString(batteries.front().string());
    qCDebug(log::lcBattery) << "using battery" << m_batteryPath;
}

void Battery::refresh() {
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
        return;
    }

    applyPercent(std::clamp(capacity, 0, 100));
    // Other values are Discharging, Full, Not charging and Unknown.
    applyCharging(readWordFile(std::filesystem::path(m_batteryPath.toStdString()) / "status") == "Charging");
    applyHasBattery(true);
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
