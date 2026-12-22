import QtQuick 2.9
import Lomiri.OnlineAccounts.Plugin 1.0

// System Settings opens it to add the account; an existing account gets the standard page with the switches
OAuthMain {
    creationComponentUrl: Qt.resolvedUrl("NewAccount.qml")
}
