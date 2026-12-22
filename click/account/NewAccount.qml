import QtQuick 2.9
import Lomiri.Components 1.3

// The app creates its account itself (PollAccount.qml); System Settings shows this if the user adds one by hand
Column {
    signal finished

    spacing: units.gu(2)

    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        wrapMode: Text.Wrap
        text: "Start Sailslack once: it adds this account itself."
    }

    Button {
        anchors.horizontalCenter: parent.horizontalCenter
        text: "OK"
        onClicked: parent.finished()
    }
}
