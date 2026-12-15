// src/system/Brightness.hpp

#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>

namespace astra {

class Brightness : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // ----- Backlight -----
    Q_PROPERTY(bool hasBacklight READ hasBacklight NOTIFY brightnessChanged)
    Q_PROPERTY(int brightnessPercent READ brightnessPercent NOTIFY brightnessChanged)
    Q_PROPERTY(qreal brightnessValue READ brightnessValue NOTIFY brightnessChanged)

    // ----- Keyboard Backlight -----
    Q_PROPERTY(bool hasKeyboardBacklight READ hasKeyboardBacklight NOTIFY keyboardBacklightChanged)
    Q_PROPERTY(qreal keyboardValue READ keyboardValue NOTIFY keyboardBacklightChanged)
    Q_PROPERTY(int keyboardBacklightValue READ keyboardBacklightValue NOTIFY keyboardBacklightChanged)
    Q_PROPERTY(int maxKeyboardBacklightValue READ maxKeyboardBacklightValue NOTIFY keyboardBacklightChanged)

public:
    explicit Brightness(QObject *parent = nullptr);

    // ----- Backlight -----
    [[nodiscard]] bool hasBacklight() const { return m_hasBacklight; }
    [[nodiscard]] int brightnessPercent() const { return m_brightnessPercent; }
    [[nodiscard]] qreal brightnessValue() const { return m_brightnessPercent / 100.0; }

    // ----- Keyboard Backlight -----
    [[nodiscard]] bool hasKeyboardBacklight() const { return m_hasKeyboardBacklight; }
    [[nodiscard]] qreal keyboardValue() const { return m_keyboardValue; }
    [[nodiscard]] int keyboardBacklightValue() const;
    [[nodiscard]] int maxKeyboardBacklightValue() const { return m_keyboardMaxRaw; }

    // ----- Backlight -----
    Q_INVOKABLE void refreshBrightness();
    // V is between 0..1, inclusive
    Q_INVOKABLE void setBrightness(qreal val);

    // ----- Backlight -----
    Q_INVOKABLE void refreshKeyboardBacklight();
    Q_INVOKABLE void updateKeyboardBacklightValue(qreal val);

signals:
    void brightnessChanged();
    void keyboardBacklightChanged();

private:
    void onBacklightFileChanged(const QString &path);
    void writeBrightness();
    void writeKeyboardBacklight();

    void detectBacklightDevice();
    void detectKeyboardBacklightDevice();

    // --- Backlight ---
    bool m_hasBacklight = false;
    QString m_backlightPath; // e.g. /sys/class/backlight/intel_backlight
    int m_backlightMaxRaw = 0;
    int m_brightnessPercent = 0;
    int m_pendingRawBrightness = 0;
    QFileSystemWatcher m_backlightWatcher;
    QTimer m_brightnessWriteDebounce;

    // --- Keyboard Backlight ---
    bool m_hasKeyboardBacklight = false;
    QString m_keyboardPath; // e.g. /sys/class/leds/platform::kbd_backlight
    int m_keyboardMaxRaw = 0;
    qreal m_keyboardValue = 0.5;
    QTimer m_keyboardWriteDebounce;
};

} // namespace astra
