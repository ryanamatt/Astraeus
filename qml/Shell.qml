// qml/Shell.qml

import Astraeus
import QtQml
import QtQuick

QtObject {
    // One bar per screen. Instantiator follows monitors being added or removed.
    property Instantiator bars: Instantiator {
        model: Application.screens

        delegate: Bar {}
    }

    // One launcher window per screen, shown only while it is open.
    property Instantiator launchers: Instantiator {
        model: Application.screens

        delegate: AppLauncher {
            required property var modelData

            monitorName: modelData.name
        }
    }
}
