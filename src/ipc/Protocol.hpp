// src/ipc/Protocol.hpp

#pragma once

#include <QDir>
#include <QStandardPaths>
#include <QString>

namespace astra::ipc {

// One request per connection. The client sends a single JSON line, the server answers with a
// single JSON line and closes.
//   request:  {"cmd":"popup","action":"open|close|toggle","target":"volume","monitor":"DP-1"}
//   reply:    {"ok":true}  or  {"ok":false,"error":"..."}
inline QString socketPath() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty()) { dir = QDir::tempPath(); }
    return dir + QStringLiteral("/astraeus.sock");
}

} // namespace astra::ipc
