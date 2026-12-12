// src/main.cpp

#include <LayerShellQt/Shell>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <qcoreapplication.h>
#include <qguiapplication.h>
#include <qqmlapplicationengine.h>

int main(int argc, char *argv[]) {
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) { qputenv("QT_QPA_PLATFORM", "wayland"); }

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName("astraeus");

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
        Qt::QueuedConnection);
    engine.loadFromModule("Astraeus", "Shell");

    return QGuiApplication::exec();
}
