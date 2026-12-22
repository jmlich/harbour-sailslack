#include <QtQuick>
#ifdef MER_EDITION_SAILFISH
#include <sailfishapp.h>
#else
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QTranslator>
#include <QLoggingCategory>
#endif

#include "notificationlistener.h"
#include "qmlsetup.h"
#include "sailslack_adaptor.h"
#include "slackclientconfig.h"

#ifdef UUITK_EDITION
// lomiri-account-polld runs the plugins listed in this file. Two bugs of Ubuntu Touch 24.04 stop a plugin added by
// the click hook: the hook links it into a folder that the service does not read, and the service starts it with
// aa-exec-click, which refuses to run while Xwayland runs. So the app, which is unconfined, adds its plugin itself,
// unconfined. The hook script rewrites the file when a package with that hook is installed; the next start adds the
// plugin again.
static void registerPollPlugin()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + "/lomiri-account-polld/plugin_data.json";
    QJsonObject plugins;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        plugins = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
    }

    const QJsonObject plugin {
        { "exec", QCoreApplication::applicationDirPath() + "/sailslack-poll" },
        { "appId", CLICK_NAME "_harbour-sailslack" },
        { "profile", "unconfined" },
        { "needsAuthData", false },
    };
    if (plugins.value(CLICK_NAME "_poll") == plugin) {
        return;
    }
    plugins.insert(CLICK_NAME "_poll", plugin);

    QDir().mkpath(QFileInfo(path).path());
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(QJsonDocument(plugins).toJson()) < 0 || !output.commit()) {
        qWarning() << "Cannot register the poll plugin in" << path << output.errorString();
        return;
    }
    qDebug() << "Poll plugin registered in" << path;
}
#endif

int main(int argc, char *argv[])
{
#ifdef MER_EDITION_SAILFISH
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    QQmlEngine *engine = view->engine();
#else
    QScopedPointer<QApplication> app(new QApplication(argc, argv));
#ifdef UUITK_EDITION
    // A confined app may only write to the folders with the name of its package
    QCoreApplication::setOrganizationName(CLICK_NAME);
#else
    QCoreApplication::setOrganizationName("harbour-sailslack");
    QGuiApplication::setDesktopFileName(APP_ID);
#endif
    QCoreApplication::setApplicationName("harbour-sailslack");
    QGuiApplication::setApplicationDisplayName("Sailslack");

    QTranslator *translator = new QTranslator(app.data());
    if (translator->load(QLocale(), "harbour-sailslack", "-", TRANSLATION_FOLDER)) {
        app->installTranslator(translator);
    }

    // The QML keeps the old Connections syntax for Qt 5.6 on Sailfish OS
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qml.connections=false"));

    // No parent: the engine must go before QApplication, which deletes the widget style first
    QScopedPointer<QQmlApplicationEngine> appEngine(new QQmlApplicationEngine());
    QQmlEngine* engine = appEngine.data();
#endif

    QSettings settings;
    QString lastVersion = settings.value("app/lastVersion").toString();
    if (lastVersion.isEmpty()) {
        qDebug() << "No last version set, removing previous access token";
        settings.remove("user/accessToken");
    }

    qDebug() << "Setting last version" << APP_VERSION;
    settings.setValue("app/lastVersion", QVariant(APP_VERSION));

    SlackClientConfig::clearWebViewCache();

    setupQml(engine);

#ifdef MER_EDITION_SAILFISH
    view->setSource(QUrl("qrc:/qml/harbour-sailslack.qml"));
    view->showFullScreen();
    QObject *root = view->rootObject();
#else
    appEngine->load(QUrl("qrc:/qml/harbour-sailslack.qml"));
    if (appEngine->rootObjects().isEmpty()) {
        return -1;
    }
    QObject *root = appEngine->rootObjects().first();
#endif

    QScopedPointer<NotificationListener> listener;
    QTimer::singleShot(0, [&]() mutable {
        listener.reset(new NotificationListener(root));
#ifdef UUITK_EDITION
        // A tapped notification starts the app with the URL; UrlOpener.qml gets the URL when the app runs already
        appEngine->rootContext()->setContextProperty("notificationListener", listener.data());
        appEngine->load(QUrl("qrc:/UrlOpener.qml"));
        registerPollPlugin();
        appEngine->load(QUrl("qrc:/PollAccount.qml"));
        if (QCoreApplication::arguments().size() > 1) {
            listener->openUrl(QCoreApplication::arguments().at(1));
        }
#endif
    });
    int result = app->exec();

    qDebug() << "Application terminating";

    return result;
}
