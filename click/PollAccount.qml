import QtQuick 2.9
import SSO.OnlineAccounts 0.1

// lomiri-account-polld runs the plugin of an app only for an enabled account of that app. The account page in System
// Settings fails on Ubuntu Touch 24.04-1.x, so the app creates the account itself; it needs no sign-in.
Item {
    id: root

    readonly property string provider: "io.github.danvratil.harbour-sailslack_account"

    AccountServiceModel {
        id: existing
        provider: root.provider
        includeDisabled: true
    }

    Account {
        id: account
        onSynced: console.log("Poll account created:", account.accountId)
    }

    AccountService {
        id: globalService
        objectHandle: account.accountServiceHandle
        autoSync: false
    }

    Repeater {
        id: services
        model: AccountServiceModel {
            includeDisabled: true
            account: account.objectHandle
        }
        delegate: Item {
            property alias service: accountService

            AccountService {
                id: accountService
                objectHandle: model.accountServiceHandle
                autoSync: false
            }
        }
    }

    Timer {
        id: enableTimer
        interval: 0
        onTriggered: {
            account.updateDisplayName("Sailslack")
            account.updateEnabled(true)
            globalService.updateServiceEnabled(true)
            for (var i = 0; i < services.count; i++) {
                services.itemAt(i).service.updateServiceEnabled(true)
            }
            account.sync()
        }
    }

    Component.onCompleted: {
        console.log("Poll accounts:", existing.count)
        if (existing.count === 0) {
            account.objectHandle = Manager.createAccount(root.provider)
            enableTimer.start()
        }
    }
}
