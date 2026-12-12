// qml/Shell.qml

import Astraeus
import QtQml
import QtQuick

// One bar per screen. Instantiator follows monitors being added or removed.
Instantiator {
    model: Application.screens

    delegate: Bar {}
}
