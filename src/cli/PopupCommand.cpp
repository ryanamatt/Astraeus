// src/cli/PopupCommand.cpp

#include "cli/PopupCommand.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTextStream>

#include "ipc/Protocol.hpp"

namespace astra::cli {

int runPopupCommand(const Args &args) {
    QTextStream err(stderr);

    QLocalSocket socket;
    const QString path = ipc::socketPath();
    socket.connectToServer(path);
    if (!socket.waitForConnected(1000)) {
        err << "astra: cannot reach the shell at " << path << " (is it running?)\n";
        return 1;
    }

    QJsonObject request{
        {QStringLiteral("cmd"), QStringLiteral("popup")},
        {QStringLiteral("action"), args.popupAction},
        {QStringLiteral("target"), args.popupTarget},
    };
    if (!args.monitor.isEmpty()) { request.insert(QStringLiteral("monitor"), args.monitor); }

    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
    if (!socket.waitForBytesWritten(1000)) {
        err << "astra: failed to send the request\n";
        return 1;
    }

    while (!socket.canReadLine()) {
        if (!socket.waitForReadyRead(2000)) {
            err << "astra: the shell did not answer\n";
            return 1;
        }
    }

    const QJsonObject response = QJsonDocument::fromJson(socket.readLine()).object();
    if (response.value(QStringLiteral("ok")).toBool()) { return 0; }

    err << "astra: " << response.value(QStringLiteral("error")).toString(QStringLiteral("unknown error")) << '\n';
    return 1;
}

} // namespace astra::cli
