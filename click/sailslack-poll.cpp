#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <QUrlQuery>
#include <iostream>

// lomiri-account-polld wakes the phone every 5 minutes and starts this program: it writes one line of JSON to stdin
// and reads {"notifications": [...]} from stdout, then posts them to the push service. The program asks Slack for the
// direct messages and mentions since the last run, for every team that Sailslack is signed into.
// The service kills it after 10 seconds, so it prints what it has after 8 seconds.

static QFile logFile;

static void writeLog(const QString& text)
{
    QTextStream stream(&logFile);
    stream << QDateTime::currentDateTime().toString(Qt::ISODate) << ' ' << text << '\n';
    std::cerr << "sailslack-poll: " << text.toStdString() << std::endl;
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    // The same file as the app (harbour-sailslack.cpp), and a second one for the time of the last message
    QCoreApplication::setOrganizationName(CLICK_NAME);
    QCoreApplication::setApplicationName("harbour-sailslack");
    QSettings appSettings;

    const QString cacheFolder = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/" CLICK_NAME;
    QDir().mkpath(cacheFolder);
    logFile.setFileName(cacheFolder + "/poll.log");
    if (logFile.size() > 100000) {
        logFile.remove();
    }
    logFile.open(QIODevice::Append | QIODevice::Text);

    // The service may start the plugin twice at once (a poll asked for while one runs); the second run waits, so it
    // reads the time saved by the first and does not notify the same messages again
    QLockFile lock(cacheFolder + "/poll.lock");
    if (!lock.tryLock(9000)) {
        writeLog("another run holds the lock");
        std::cout << "{\"notifications\":[]}" << std::endl;
        return 0;
    }
    QSettings pollSettings(CLICK_NAME, "poll");

    std::string input;
    std::getline(std::cin, input);
    writeLog("started, input " + QString::fromStdString(input));

    // A test sets another server
    const QString apiUrl = qEnvironmentVariable("SAILSLACK_POLL_API", "https://slack.com/api");

    QJsonArray notifications;
    QNetworkAccessManager network;
    int pending = 0;

    appSettings.beginGroup("team");
    const QStringList teams = appSettings.childGroups();
    for (const QString& team : teams) {
        const QString token = appSettings.value(team + "/accessToken").toString();
        const QString userId = appSettings.value(team + "/userId").toString();
        const bool notifyAllMessages = appSettings.value(team + "/notifyAllMessages", false).toBool();
        if (token.isEmpty() || userId.isEmpty()) {
            continue;
        }

        // A search with only a date returns the newest messages of all conversations the user can read
        QUrlQuery query;
        query.addQueryItem("query", "after:" + QDate::currentDate().addDays(-2).toString(Qt::ISODate));
        query.addQueryItem("sort", "timestamp");
        query.addQueryItem("sort_dir", "desc");
        query.addQueryItem("count", "100");
        QUrl url(apiUrl + "/search.messages");
        url.setQuery(query);
        QNetworkRequest request(url);
        request.setRawHeader("Authorization", "Bearer " + token.toUtf8());

        QNetworkReply* reply = network.get(request);
        pending++;
        QObject::connect(reply, &QNetworkReply::finished, [&, reply, team, userId, notifyAllMessages]() {
            reply->deleteLater();
            pending--;
            const QJsonObject response = QJsonDocument::fromJson(reply->readAll()).object();
            if (!response.value("ok").toBool()) {
                writeLog(team + ": error " + reply->errorString() + " " + response.value("error").toString());
            } else {
                const QJsonArray matches = response.value("messages").toObject().value("matches").toArray();
                const QString key = team + "/lastTimestamp";
                const QString lastTimestamp = pollSettings.value(key).toString();
                QString newestTimestamp = lastTimestamp;
                // Newest first; Slack timestamps have the same length, so they compare as strings
                QStringList channelsDone;
                int found = 0;
                for (const QJsonValue& value : matches) {
                    const QJsonObject message = value.toObject();
                    const QString timestamp = message.value("ts").toString();
                    if (timestamp > newestTimestamp) {
                        newestTimestamp = timestamp;
                    }
                    if (lastTimestamp.isEmpty() || timestamp <= lastTimestamp || message.value("user") == userId) {
                        continue;
                    }
                    const QJsonObject channel = message.value("channel").toObject();
                    const QString text = message.value("text").toString();
                    const bool direct = channel.value("is_im").toBool() || channel.value("is_mpim").toBool();
                    if (!notifyAllMessages && !direct && !text.contains("<@" + userId + ">")) {
                        continue;
                    }
                    found++;
                    // One notification for each conversation, with its newest message
                    const QString channelId = channel.value("id").toString();
                    if (channelsDone.contains(channelId)) {
                        continue;
                    }
                    channelsDone.append(channelId);

                    const QString sender = message.value("username").toString();
                    const QString title = direct ? sender : "#" + channel.value("name").toString() + " " + sender;
                    const QString body = text.length() > 100 ? text.left(97) + "..." : text;
                    const QJsonObject card {
                        { "summary", title },
                        { "body", body },
                        { "popup", true },
                        { "persist", true },
                        { "icon", "file://" + QCoreApplication::applicationDirPath() + "/../share/icons/hicolor/256x256/apps/harbour-sailslack.png" },
                        // The same URL as a notification of the app (NotificationListener::channelUrl)
                        { "actions", QJsonArray { QString("sailslack://channel/%1/%2").arg(team, channelId) } },
                    };
                    const QJsonObject notification {
                        { "card", card },
                        { "tag", channelId },
                        { "sound", true },
                        { "vibrate", true },
                    };
                    notifications.append(QJsonObject { { "notification", notification } });
                    writeLog(team + ": notify " + channelId + " " + timestamp);
                }
                // The first run only remembers where to start
                pollSettings.setValue(key, newestTimestamp.isEmpty() ? QString::number(QDateTime::currentSecsSinceEpoch()) : newestTimestamp);
                writeLog(team + ": " + QString::number(matches.size()) + " messages, " + QString::number(found) + " new for the user"
                    + (lastTimestamp.isEmpty() ? " (first run)" : ""));
            }
            if (pending == 0) {
                app.quit();
            }
        });
    }
    appSettings.endGroup();

    if (pending > 0) {
        QTimer::singleShot(8000, &app, [&]() {
            writeLog("timeout, " + QString::number(pending) + " teams without an answer");
            app.quit();
        });
        app.exec();
    } else {
        writeLog("no team with a token");
    }

    const QJsonObject output { { "notifications", notifications } };
    std::cout << QJsonDocument(output).toJson(QJsonDocument::Compact).toStdString() << std::endl;
    writeLog(QString::number(notifications.size()) + " notifications");
    return 0;
}
